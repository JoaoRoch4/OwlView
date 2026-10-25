"""The phone: its temperature, adb or rish, installing and opening the app, its log."""

from __future__ import annotations

import json
import shutil
import sys
import time
from collections.abc import Callable
from pathlib import Path

from .common import Failure, capture, running_natively, step, stream, termux
from .variant import APP_PACKAGE, current

# The app's package; current().package is the one this run installs (the
# app's, or the debuggable APK's beside it). Never frozen by the boost (a
# prefix: the debuggable one too).
PACKAGE = APP_PACKAGE


# What adb and pm print for an APK signed with another key than the
# installed app's (the first release-signed install over a debug-signed app).
OTHER_KEY = "INSTALL_FAILED_UPDATE_INCOMPATIBLE"


# In Download so that rish's shell can read it.
SHARED_APK = Path("/storage/emulated/0/Download/_qtmediaplayer.apk")


# Battery temperature above which no build starts: the user's choice on
# 2026-10-16 (it was 42), so in practice ColorOS's own thermal limits rule. A
# lithium battery ages fast above about 60 °C, and the phone shuts down first.
HOT_CELSIUS = 90.0


MDNS_ADB_PORT = "5038"  # A Fedora adb server of its own, for mDNS only.


def check_temperature(force: bool) -> None:
    """Refuses to start when the phone is hot, unless forced."""
    code, out = capture(termux("termux-battery-status"), timeout=30)
    try:
        celsius = float(json.loads(out)["temperature"])
    except (ValueError, KeyError, TypeError):
        print(f"(no battery temperature: termux-battery-status gave {code})")
        return
    print(f"Battery at {celsius:.1f} °C")
    if celsius >= HOT_CELSIUS and not force:
        raise Failure(f"the phone is at {celsius:.1f} °C: let it cool down, "
                      "or pass --force")


def connect(port: str | None = None) -> str | None:
    """`native --adb [port]`: Termux's adb connected; its serial, or None."""
    # `native --adb` is native-run's own (also natively), not a command.
    code, out = capture(["native", "--adb", *([port] if port else [])],
                        timeout=60)
    lines = out.strip().splitlines()
    return lines[-1].strip() if code == 0 and lines else None


def mdns_ports() -> list[str]:
    """Wireless debugging ports announced over mDNS (_adb-tls-connect._tcp).

    Asked of a Fedora adb server of its own on MDNS_ADB_PORT, since the one
    on 5037 may be Termux's, which has no mDNS. Empty when nothing answers.
    """
    if shutil.which("adb") is None or running_natively():
        return []  # Natively, adb is Termux's.
    ports: list[str] = []
    try:
        for _ in range(6):  # Discovery takes a moment after the server starts.
            _, out = capture(["adb", "-P", MDNS_ADB_PORT, "mdns", "services"],
                             timeout=15)
            ports = [line.split()[-1].rsplit(":", 1)[-1]
                     for line in out.splitlines()
                     if "_adb-tls-connect._tcp" in line]
            if ports:
                break
            time.sleep(1)
    finally:
        capture(["adb", "-P", MDNS_ADB_PORT, "kill-server"], timeout=15)
    return ports


def adb_serial(port: str | None, prompt: bool = True) -> str | None:
    """The phone's adb serial, connecting Termux's adb when it isn't.

    In order: the port given; an existing connection, or the port found
    through rish (Shizuku), both by `native --adb`; the ports announced over
    mDNS; and, run from a terminal (prompt), the port the user reads in
    Developer options, which this opens on the phone. Wireless debugging is
    never switched on from here: that restarts adbd and drops Shizuku.
    """
    if port:
        serial = connect(port)
        if serial:
            return serial
        print(f"(could not connect on port {port})")
    serial = connect()
    if serial:
        return serial
    for found in mdns_ports():
        print(f"(wireless debugging announced over mDNS on port {found})")
        serial = connect(found)
        if serial:
            return serial
    # Not in the native re-run: there stdin is the tmux pane of `native`'s
    # session, a terminal nobody types in, so the prompt hung there (and
    # opened Developer options on the phone) until the run was killed.
    if prompt and sys.stdin.isatty():
        capture(termux("am", "start", "-a",
                       "android.settings.APPLICATION_DEVELOPMENT_SETTINGS"))
        typed = input("Wireless debugging port (Developer options > Wireless "
                      "debugging, opened on the phone; Enter to skip): ")
        if typed.strip():
            serial = connect(typed.strip())
            if serial:
                return serial
    warn_no_adb("can't install or follow the app's log through it")
    return None


def adb(serial: str, *args: str) -> list[str]:
    """An adb command for the phone, run with Termux's adb."""
    return termux("adb", "-s", serial, *args)


def check_same_key(lines: list[str]) -> None:
    """Stops when the installed app is signed with another key. Never
    uninstalls it: that loses the playlists, positions and settings."""
    if any(OTHER_KEY in line for line in lines):
        package = current().package
        raise Failure(
            f"the installed {package} is signed with another key (the debug "
            "key before 2026-10-25?); it updates only once uninstalled, which "
            f"loses its data: adb uninstall {package}, then run this again")


def install_with_adb(serial: str, apk: Path) -> None:
    """adb install -r, then the package's version and update time."""
    with step(f"install (adb, {serial})"):
        code, lines = stream(adb(serial, "install", "-r", str(apk)))
        check_same_key(lines)
        if code != 0:
            raise Failure("adb install failed")
    _, out = capture(adb(serial, "shell", "dumpsys", "package",
                         current().package))
    for line in out.splitlines():
        if "lastUpdateTime" in line or "versionName" in line:
            print(line.strip())


def rish_works() -> bool:
    """Whether rish is here and Shizuku answers."""
    return (shutil.which("rish") is not None and
            capture(["rish", "-c", "true"], timeout=20)[0] == 0)


def install_with_rish(apk: Path) -> None:
    """pm install as the shell user, through rish (Shizuku)."""
    with step("install (rish, pm install)"):
        shutil.copyfile(apk, SHARED_APK)
        tmp = f"/data/local/tmp/{SHARED_APK.name}"
        code, lines = stream(["rish", "-c",
                              f"cp {SHARED_APK} {tmp} && rm {SHARED_APK} && "
                              f"pm install -r {tmp}; status=$?; rm -f {tmp}; "
                              "exit $status"])
        check_same_key(lines)  # rish exits 0 whatever happened.
        if code != 0:
            raise Failure("pm install failed")


def open_app(serial: str | None) -> bool:
    """Starts the app; True when it started."""
    if serial:
        args = adb(serial, "shell", "am", "start", "-n", current().activity)
    else:  # Termux's own am.
        args = termux("am", "start", "-n", current().activity)
    code, out = capture(args)
    return code == 0 and "Error" not in out and "does not exist" not in out


def follow_log(serial: str) -> None:
    """The app's logcat, minus the system's chatter, until Ctrl+C."""
    pid = ""
    for _ in range(10):
        _, out = capture(adb(serial, "shell", "pidof", current().package))
        pid = out.strip()
        if pid:
            break
        time.sleep(1)
    if not pid:
        raise Failure("the app is not running, so there is no log to follow")
    noise = ("Oplus", "BufferQueue", "BufferPool", "VRI[", "ViewRootImpl",
             "HWUI", "ResourcesManager")
    print(f"\n==> log of {current().package} (pid {pid}); Ctrl+C to stop",
          flush=True)
    try:
        stream(adb(serial, "logcat", f"--pid={pid}", "*:I"),
               show=lambda line: not any(tag in line for tag in noise))
    except KeyboardInterrupt:
        print()


def notify_no_access(what: str) -> None:
    """A notification on the phone (Termux:API) when neither adb nor Shizuku
    answers: the user asked to be told (2026-10-17). A tap opens Developer
    options; the id is adb-wifi's, so one replaces the other."""
    capture(termux(
        "termux-notification", "--id", "adb-wifi", "--priority", "high",
        "--title", "buildApk: sem Shizuku nem depuração sem fio",
        "--content", f"{what} Ligue o Shizuku ou a depuração sem fio. "
        "Toque para abrir as Opções do desenvolvedor.",
        "--action",
        "am start -a android.settings.APPLICATION_DEVELOPMENT_SETTINGS"),
        timeout=30)


_adb_warned: list[bool] = [False]  # Once per run.


def warn_no_adb(what: str) -> None:
    """The user is told whenever adb is down, even when rish goes on in its
    place (their request, 2026-10-25, after a build went on through rish
    unannounced): a line here, so also in the run's log, and a notification
    on the phone whose tap opens Developer options. Unlike the others (the
    user asked): an id of its own, so no other replaces it, three buzzes, a
    red light, and a voice saying it (termux-tts-speak, Google's Portuguese)
    in place of the notification sound, which is the system's for every
    notification. Once per run."""
    if _adb_warned[0]:
        return
    _adb_warned[0] = True
    print(f"\n(adb is down: {what}. Wireless debugging off, or its port "
          "changed? `native --adb` connects again)", flush=True)
    capture(termux(
        "termux-notification", "--id", "buildapk-adb", "--priority", "max",
        "--vibrate", "300,150,300,150,300",
        "--led-color", "ff0000",
        "--title", "⚠ buildApk: o adb caiu",
        "--content", "A depuração sem fio não responde. Toque para abrir as "
        "Opções do desenvolvedor; depois `native --adb` conecta de novo.",
        "--action",
        "am start -a android.settings.APPLICATION_DEVELOPMENT_SETTINGS"),
        timeout=30)
    capture(termux("termux-tts-speak", "-l", "pt", "-n", "BR",
                   "Atenção: o adb caiu."), timeout=30)


def phone_shell() -> Callable[[str], str] | None:
    """A way to run shell commands on the phone as the shell user: adb when
    connected, else rish; None with neither."""
    serial = connect()
    if serial:
        return lambda command: capture(adb(serial, "shell", command),
                                       timeout=120)[1]
    warn_no_adb("the boost goes on through rish (Shizuku), if it answers")
    if rish_works():
        return lambda command: capture(["rish", "-c", command],
                                       timeout=120)[1]
    return None
