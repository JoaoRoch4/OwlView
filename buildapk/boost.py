"""The boost: the other apps frozen and the phone at high performance while building."""

from __future__ import annotations

import json
import time
from collections.abc import Callable
from collections.abc import Generator
from contextlib import contextmanager
from pathlib import Path

from .common import available_mb, step
from .phone import PACKAGE, notify_no_access, phone_shell


# The boost (see boost()): what it froze and the power settings it changed,
# kept until restored, so a run that dies is undone by the next one.
BOOST_STATE = Path(".buildApk-boost.json")


# Never frozen: Termux and what it needs, the user's security and VPN apps,
# this app. The home screen, the keyboard and whatever plays sound are kept
# too, found at run time.
KEEP_PREFIXES = (
    "com.termux", "io.github.swiftstagrime.termuxrunner",
    "com.maazm7d.termuxhub", "moe.shizuku.", "com.anthropic.",
    "ch.protonvpn.", "proton.android.", "com.x8bit.bitwarden",
    "call.blacklist.", "com.microsoft.windowsintune.", PACKAGE,
    # Every app's WebView: suspending it breaks pages inside other apps.
    "com.google.android.webview", "com.android.webview",
    "com.google.android.trichromelibrary",
    # Messages must keep arriving during a build.
    "com.whatsapp", "org.telegram.", "org.thoughtcrime.securesms",
    # Mail: a force-stopped app gets no push until it is opened again.
    "com.microsoft.office.outlook", "com.google.android.gm", "ch.protonmail.",
    # 2FA codes may be needed meanwhile.
    "com.azure.authenticator", "com.google.android.apps.authenticator2",
)


# System apps worth freezing besides the user's own (pm list packages -3).
HEAVY_SYSTEM_APPS = (
    "com.android.chrome", "com.google.android.youtube",
    "com.google.android.apps.youtube.music",
)


# Frozen whenever installed, running or not, so they can't start mid-build
# (the user's request: every Firefox).
ALWAYS_FREEZE = (
    "org.mozilla.firefox", "org.mozilla.firefox_beta", "org.mozilla.fenix",
    "org.mozilla.focus",
)


def kept_packages(shell: Callable[[str], str]) -> set[str]:
    """What is never frozen besides KEEP_PREFIXES: the home screen, the
    keyboard, and the apps playing sound (a media session PLAYING, or audio
    focus held), so the user's music goes on."""
    kept: set[str] = set()
    home = shell("cmd package resolve-activity --brief "
                 "-a android.intent.action.MAIN "
                 "-c android.intent.category.HOME").strip().splitlines()
    if home and "/" in home[-1]:
        kept.add(home[-1].split("/")[0])
    keyboard = shell("settings get secure default_input_method").strip()
    if "/" in keyboard:
        kept.add(keyboard.split("/")[0])
    package = None
    for line in shell("dumpsys media_session").splitlines():
        if "package=" in line:
            package = line.split("package=", 1)[1].split()[0]
        elif "state=PLAYING" in line and package:
            kept.add(package)
    for line in shell("dumpsys audio").splitlines():
        if "-- pack: " in line and "loss: none" in line:
            kept.add(line.split("-- pack: ", 1)[1].split()[0])
    return kept


def unboost(shell: Callable[[str], str], state: dict) -> None:
    """Undoes a boost: unsuspends what it froze, puts the power settings
    back."""
    for package in state.get("frozen", []):
        shell(f"pm unsuspend {package}")
    if state.get("low_power") == "1":
        shell("cmd power set-mode 1")
    perf = state.get("high_performance_mode_on")
    if perf in ("0", "1"):
        shell(f"settings put system high_performance_mode_on {perf}")
    BOOST_STATE.unlink(missing_ok=True)


def restore_leftover_boost(shell: Callable[[str], str] | None) -> None:
    """A boost a dead run left behind, undone."""
    if not BOOST_STATE.exists() or shell is None:
        return
    state = json.loads(BOOST_STATE.read_text(encoding="utf-8"))
    print(f"(undoing the boost of an earlier run: "
          f"{len(state.get('frozen', []))} apps unfrozen)")
    unboost(shell, state)


def cpu_max_mhz() -> str:
    """The big cores' current frequency cap, to see the power mode work."""
    try:
        khz = Path("/sys/devices/system/cpu/cpu7/cpufreq/scaling_max_freq")
        return f"{int(khz.read_text()) // 1000} MHz"
    except (OSError, ValueError):
        return "?"


@contextmanager
def boost(enabled: bool) -> Generator[None, None, None]:
    """While the build runs: battery saver off and ColorOS's high
    performance mode on, the other apps force-stopped and suspended (pm
    suspend: they can't start again meanwhile), cached processes killed.
    Everything goes back afterwards, even when the build fails. The shell
    user can't raise Termux's priority itself (no renice up across uids, no
    cpuset writes); Termux already runs in top-app or foreground with all
    eight cores, so the gain is power and memory. Neither lifts thermal
    throttling: at a skin temperature of 42 °C (thermal status 2) ColorOS
    capped the big cores at 1804 of 2112 MHz and the little ones at 1612 of
    2016, whatever the power mode; doing less work (precompiled headers, QML
    as bytecode, ccache) is what helps there."""
    shell = phone_shell() if enabled else None
    restore_leftover_boost(shell)
    if shell is None:
        if enabled:
            print("\n(no adb or Shizuku: building without the boost)")
            notify_no_access("Compilando sem congelar os outros apps.")
        yield
        return
    with step("boost"):
        before_mb, before_cap = available_mb(), cpu_max_mhz()
        state = {
            "low_power": shell("settings get global low_power").strip(),
            # ColorOS keeps it in the system table, not global.
            "high_performance_mode_on":
                shell("settings get system high_performance_mode_on").strip(),
            "frozen": [],
        }
        third_party = {line.split(":", 1)[1].strip() for line in
                       shell("pm list packages -3").splitlines()
                       if line.startswith("package:")}
        running = {line.strip().split(":")[0] for line in
                   shell("ps -A -o NAME").splitlines()[1:]}
        kept = kept_packages(shell)
        state["frozen"] = sorted(
            package for package in
            (running & (third_party | set(HEAVY_SYSTEM_APPS))) |
            (third_party & set(ALWAYS_FREEZE))
            if package not in kept and not package.startswith(KEEP_PREFIXES))
        # Written first: if this run dies, the next one undoes it.
        BOOST_STATE.write_text(json.dumps(state), encoding="utf-8")
        shell("cmd power set-mode 0; "
              "settings put system high_performance_mode_on 1")
        if state["frozen"]:
            shell("; ".join(f"am force-stop {package}; "
                            f"pm suspend {package} >/dev/null"
                            for package in state["frozen"]))
        shell("am kill-all")
        time.sleep(2)
        print(f"froze {len(state['frozen'])} apps "
              f"({', '.join(state['frozen']) or 'none'}); kept "
              f"{', '.join(sorted(kept)) or 'nothing extra'}")
        print(f"free memory {before_mb} -> {available_mb()} MB; big cores' "
              f"cap {before_cap} -> {cpu_max_mhz()}")
    try:
        yield
    finally:
        with step("unboost"):
            unboost(shell, state)
