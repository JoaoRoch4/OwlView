#!/data/data/com.termux/files/usr/bin/python3
"""Sets up a new Termux for OwlView's work, from nothing to a built APK.

Written on 2026-12-12, when the user's Termux was formatted ("Faz um script
que clona todos esses repos e compila porque formatei o termux"). It runs in
native Termux (not in the proot), through tools/termux/bootstrap.sh, and puts
back what lived only there:

- Termux's packages, `gh` logged in, the shells' tmux session `ibh` that
  `native` opens its windows in (Termux's shells only: the container can
  share this home), zsh as the login shell, with completion and
  zsh-autosuggestions;
- the repositories cloned in ~/projects of Termux itself (2026-12-13), as
  the container has them;
- the Fedora container in proot-distro, set up by setup-fedora.py (the
  repositories in ~/projects, the dnf packages, Claude Code), with `gh`'s
  login passed in;
- `native` (the maestro's native/, from the container's clone), on Termux's
  PATH and the container's;
- the LLVM of ~/llvm-<major> (an artifact of JoaoRoch4/termux-llvm);
- vcpkg in ~/vcpkg at the commit of .github/vcpkg-commit, its tool built
  from source, and ~/vcpkg-triplets;
- the Android SDK (cmdline-tools 22.0: from 23 on the sdkmanager is an
  x86_64 binary), the platform, build-tools and NDK r30, the NDK patched
  for Termux (tools/termux/termux-patch-ndk.sh);
- Qt for Android of the same version as Termux's Qt, from download.qt.io,
  and androiddeployqt built from qtbase (tools/termux/androiddeployqt);
- Gradle's aapt2 (the Maven one is x86_64);
- a check of the signing keys, which it never creates: the release key is
  the user's copy (the PC's ~/.android), and without it the app can never
  be updated again;
- the maestro, built natively from the container's clone: its tests first
  (preset termux-tests, the proof its main asks for, logged in its
  logs/native-proof.log), then the program (preset termux); then the app itself (preset android),
  each only after what it needs.

Each step checks whether it is done before doing anything, so the script
can run again after a failure, and `--list` says what is missing. Nothing
here runs a general `pkg upgrade`: Termux's Qt has to stay the version of
the Qt for Android and of androiddeployqt.

    python3 tools/termux/setup-termux.py [--list] [--only a,b] [--skip a,b] [--dry-run]
"""

from __future__ import annotations

import argparse
import dataclasses
import hashlib
import json
import os
import re
import shlex
import shutil
import subprocess
import sys
import tempfile
import urllib.request
import xml.etree.ElementTree as ElementTree
from collections.abc import Callable, Sequence
from pathlib import Path

PREFIX = Path(os.environ.get("PREFIX", "/data/data/com.termux/files/usr"))
HOME = Path.home()
# This script's checkout of the OwlView (the bootstrap's clone, or any other).
REPO = Path(__file__).resolve().parents[2]
TOOLS = REPO / "tools" / "termux"
GITHUB_OWNER = "JoaoRoch4"
# The container's user (the user, 2026-12-14: "Cria o usuario joao sem
# senha caso nao exista"); root until then.
CONTAINER_USER = "joao"

# Termux's packages, by what they are for. The names were checked in
# termux-packages (packages/ and x11-packages/) on 2026-12-12.
PACKAGES: tuple[tuple[str, tuple[str, ...]], ...] = (
    ("everyday tools", ("git", "gh", "python", "curl", "unzip", "7zip", "patchelf",
                        "jq", "tmux", "zsh", "zsh-completions", "termux-api")),
    ("the container", ("proot-distro",)),
    ("C++ builds", ("cmake", "ninja", "clang", "lld", "ccache")),
    # yt-dlp's Makefile and android/gallerydl/Makefile make the APK's two
    # zips (2026-12-20: "compilar o gallerydl e ytpdl com o make"); yt-dlp's
    # downloads its yt-dlp-ejs wheel by pip.
    ("the APK's yt-dlp and gallery-dl zips", ("make", "zip", "python-pip")),
    # C/C++ made into WebAssembly natively (ImageBoardHelper's wasm_build; the
    # user, 2026-12-22: "instala o emsdk no termux"): Termux's own Emscripten,
    # which profile.d puts on the PATH; the container has emsdk instead.
    ("WebAssembly (Emscripten)", ("emscripten",)),
    ("the APK: Java, Gradle and Android's tools",
     ("openjdk-25", "gradle", "aapt2", "apksigner", "d8", "kotlin", "android-tools")),
    # The host Qt: its moc, rcc, qmlcachegen… build the app for Android.
    ("Qt (the host tools of the app's build)",
     ("qt6-qtbase", "qt6-qtdeclarative", "qt6-qtsvg", "qt6-qtmultimedia",
      "qt6-qttools", "qt6-qtshadertools", "qt6-qtimageformats",
      "qt6-qttranslations")),
)

DISTRO = "fedora"
# The LLVM 23.1.7 build (2026-12-06) of JoaoRoch4/termux-llvm. Its artifact
# lasts 30 days: once it is gone, run the workflow again (its README) and
# pass the new run with --llvm-run.
LLVM_RUN = "47572426402"
LLVM_MAJOR = "23"
SDK = HOME / "android-sdk"
CMDLINE_TOOLS_ZIP = "commandlinetools-linux-15859902_latest.zip"
CMDLINE_TOOLS_SHA1 = "040d3996a65543d22ec4bf73e4c37aa37a8d4af4"
# What CMakeLists.txt and the presets pin (the root CLAUDE.md, "Versões").
SDK_PACKAGES = ("platforms;android-37.2", "build-tools;37.0.0", "ndk;30.0.16248370")
NDK = SDK / "ndk" / "30.0.16248370"
QT_REPOSITORY = "https://download.qt.io/online/qtsdkrepository/all_os/android"
# The modules the app links (Core, Quick, QuickControls2, Svg, Multimedia,
# Network, Test, the translations) and the tools of its build.
QT_MODULES = ("qtbase", "qtsvg", "qtdeclarative", "qttools", "qttranslations")
QT_ADDONS = ("qtmultimedia", "qtshadertools", "qtimageformats")
AAPT2_LINE = f"android.aapt2FromMavenOverride={PREFIX}/bin/aapt2"
PROFILE_LINE = 'case ":$PATH:" in *":$HOME/.local/bin:"*) ;; *) PATH="$PATH:$HOME/.local/bin" ;; esac'
# The tmux line of the first version, which ran in the container too: with
# `proot-distro login --termux-home` the container's ~/.bashrc and ~/.zshrc
# are these files, and each container shell started a tmux server of its own,
# with an `ibh` that `native` never sees (2026-12-14). The shell step puts
# the line below in its place.
OLD_TMUX_LINE = ('if [ -z "$TMUX" ] && command -v tmux >/dev/null; then '
                 "tmux has-session -t ibh 2>/dev/null || tmux new-session -d -s ibh; fi")
TMUX_LINES = (
    "# The native tmux session that `native` opens its windows in (setup-termux.py).",
    # Termux alone: it sets TERMUX_VERSION in its sessions and in `native`'s
    # jobs, and the container doesn't, even sharing this home.
    'if [ -n "$TERMUX_VERSION" ] && [ -z "$TMUX" ] && command -v tmux >/dev/null; then '
    "tmux has-session -t ibh 2>/dev/null || tmux new-session -d -s ibh; fi",
)
# zsh with completion on both sides (the user, 2026-12-14: "instala o zsh com
# autocomplete em ambos os lados"): zsh's own (compinit, with Termux's
# zsh-completions) and zsh-autosuggestions. Termux has no package of the
# latter, so it is a clone at a release tag in this home, which the container
# can share; there Fedora's package (setup-fedora.py) comes first.
AUTOSUGGESTIONS_URL = "https://github.com/zsh-users/zsh-autosuggestions"
AUTOSUGGESTIONS_TAG = "v0.7.1"
# The tag's commit, checked after the clone: a tag can be moved, and every
# zsh sources this code.
AUTOSUGGESTIONS_COMMIT = "e52ee8ca55bcc56a17c828767a3f98f22a68d4eb"
AUTOSUGGESTIONS = HOME / ".local" / "share" / "zsh" / "plugins" / "zsh-autosuggestions"
# What ~/.zshrc gets. ~/.bashrc has the PATH and rish's variable, but zsh
# reads neither it nor ~/.profile. Each side keeps its own history and
# completion dump: they have different commands and completion functions.
ZSH_LINES = (
    "# zsh: completion and suggestions, in Termux and in the container (setup-termux.py).",
    'typeset -U path && path=("$HOME/.local/bin" $path)',
    "export RISH_APPLICATION_ID=com.termux",
    "if [[ -o interactive ]]; then",
    "  if [[ -n $TERMUX_VERSION ]]; then _side=termux; else _side=container; fi",
    "  HISTFILE=~/.zsh_history_$_side HISTSIZE=50000 SAVEHIST=50000",
    "  setopt hist_ignore_dups inc_append_history",
    "  [[ -d ~/.cache/zsh ]] || mkdir -p ~/.cache/zsh",
    "  autoload -Uz compinit && compinit -i -d ~/.cache/zsh/zcompdump-$_side-$ZSH_VERSION",
    "  zstyle ':completion:*' menu select",
    "  zstyle ':completion:*' matcher-list 'm:{a-z}={A-Z}'",
    "  (( $+commands[fadb] )) && compdef fadb=adb",
    "  for _f in /usr/share/zsh-autosuggestions/zsh-autosuggestions.zsh \\",
    f"            ~/{AUTOSUGGESTIONS.relative_to(HOME)}/zsh-autosuggestions.zsh; do",
    "    [[ -r $_f ]] && { source $_f; break; }",
    "  done",
    "  unset _f _side",
    "fi",
)
CACHE = HOME / ".cache" / "owlview-setup"


@dataclasses.dataclass
class Context:
    """What every step reads: where things go and whether to run anything."""

    dry_run: bool
    container_user: str
    llvm_run: str

    @property
    def rootfs(self) -> Path:
        """The container's root as native Termux sees it.

        proot-distro's layout changed between versions; the newest has
        containers/<distro>/rootfs, an older one installed-rootfs/<distro>.
        """
        base = PREFIX / "var" / "lib" / "proot-distro"
        for candidate in (base / "containers" / DISTRO / "rootfs",
                          base / "installed-rootfs" / DISTRO):
            if (candidate / "etc").is_dir():
                return candidate
        return base / "containers" / DISTRO / "rootfs"

    @property
    def container_home(self) -> str:
        """The user's home inside the container."""
        return "/root" if self.container_user == "root" else f"/home/{self.container_user}"

    @property
    def projects(self) -> Path:
        """The container's ~/projects, seen from Termux."""
        return self.rootfs / self.container_home.lstrip("/") / "projects"

    def run(self, command: Sequence[str], cwd: Path | None = None, check: bool = True,
            env: dict[str, str] | None = None, stdin: str | None = None) -> bool:
        """Runs a command, echoing it first; in a dry run, only echoes it."""
        where = f" (in {cwd})" if cwd else ""
        print(f"  $ {shlex.join(command)}{where}", flush=True)
        if self.dry_run:
            return True
        try:
            done = subprocess.run(command, cwd=cwd, check=False, input=stdin, text=True,
                                  env={**os.environ, **env} if env else None)
        except OSError as error:
            raise StepFailed(f"`{command[0]}`: {error.strerror}") from error
        if check and done.returncode != 0:
            raise StepFailed(f"`{command[0]}` exited with {done.returncode}")
        return done.returncode == 0

    def in_container(self, script: str, user: str | None = None,
                     stdin: str | None = None) -> bool:
        """Runs a bash script in the container, as `user` (default: the user)."""
        command = ["proot-distro", "login", DISTRO]
        who = user or self.container_user
        if who != "root":
            command += ["--user", who]
        return self.run([*command, "--", "bash", "-lc", script], stdin=stdin)


class StepFailed(Exception):
    """A step that couldn't finish; the others still run."""


def quiet(command: Sequence[str], cwd: Path | None = None) -> str | None:
    """A command's output, or None when it fails or doesn't exist."""
    try:
        done = subprocess.run(command, cwd=cwd, capture_output=True, text=True,
                              check=False, timeout=120)
    except (OSError, subprocess.TimeoutExpired):
        return None
    return done.stdout if done.returncode == 0 else None


def download(url: str, target: Path, sha1: str | None = None) -> None:
    """Downloads url to target, checking its SHA-1 when one is given."""
    print(f"  download {url}", flush=True)
    target.parent.mkdir(parents=True, exist_ok=True)
    partial = target.with_name(target.name + ".part")
    digest = hashlib.sha1()
    with urllib.request.urlopen(url, timeout=120) as response, partial.open("wb") as out:
        while chunk := response.read(1 << 20):
            digest.update(chunk)
            out.write(chunk)
    if sha1 and digest.hexdigest() != sha1.lower():
        partial.unlink()
        raise StepFailed(f"{url}: SHA-1 {digest.hexdigest()}, expected {sha1}")
    partial.replace(target)


def read_url(url: str) -> str:
    with urllib.request.urlopen(url, timeout=120) as response:
        return response.read().decode()


def host_qt_version() -> str | None:
    """The version of Termux's Qt, from its CMake package."""
    # Qt 6 writes the version in the Impl file, which the ConfigVersion file
    # includes; the plain file is read too, for a Qt that writes it there.
    folder = PREFIX / "lib" / "cmake" / "Qt6Core"
    for name in ("Qt6CoreConfigVersionImpl.cmake", "Qt6CoreConfigVersion.cmake"):
        config = folder / name
        if config.exists() and (
                found := re.search(r'set\(PACKAGE_VERSION "([0-9.]+)"\)', config.read_text())):
            return found.group(1)
    return None


def preset_qt_version() -> str | None:
    """The Qt for Android version the `android` preset points at."""
    presets = json.loads((REPO / "CMakePresets.json").read_text())
    for preset in presets["configurePresets"]:
        chain = preset.get("cacheVariables", {}).get("VCPKG_CHAINLOAD_TOOLCHAIN_FILE", "")
        if preset["name"] == "android" and (found := re.search(r"/Qt/([0-9.]+)/", chain)):
            return found.group(1)
    return None


def newest_llvm() -> Path | None:
    """The ~/llvm-<major> with the highest major and a clang."""
    found = [(int(d.name.split("-")[1]), d) for d in HOME.glob("llvm-[0-9]*")
             if d.name.split("-")[1].isdigit() and (d / "bin" / "clang").exists()]
    return max(found)[1] if found else None


# ---------------------------------------------------------------- the steps

def all_packages() -> list[str]:
    return [name for _, names in PACKAGES for name in names]


def packages_missing() -> list[str]:
    return [n for n in all_packages()
            if "install ok installed" not in (quiet(["dpkg", "-s", n]) or "")]


def packages_done(_: Context) -> bool:
    return not packages_missing()


def packages_run(ctx: Context) -> None:
    # Qt is in Termux's x11 repository.
    if "install ok installed" not in (quiet(["dpkg", "-s", "x11-repo"]) or ""):
        ctx.run(["pkg", "install", "-y", "x11-repo"])
    missing = packages_missing()
    for why, names in PACKAGES:
        if wanted := [n for n in names if n in missing]:
            print(f"  {why}: {' '.join(wanted)}")
    ctx.run(["pkg", "install", "-y", *missing])


def shell_files() -> list[Path]:
    return [HOME / ".bashrc", HOME / ".zshrc"]


def append_once(path: Path, lines: Sequence[str], ctx: Context,
                key: str | None = None) -> None:
    """Appends `lines` to `path` unless they are there (only `key`, when given)."""
    text = path.read_text(errors="replace") if path.exists() else ""
    if (key in text) if key else all(line in text for line in lines):
        return
    print(f"  {path}: {(key or lines[-1])[:60]}…")
    if not ctx.dry_run:
        with path.open("a") as out:
            out.write(("\n" if text and not text.endswith("\n") else "")
                      + "\n".join(lines) + "\n")


def old_tmux_line_in(path: Path) -> bool:
    """Whether `path` still has the first version's tmux line, on a line of its own.

    Compared line by line: OLD_TMUX_LINE is not a part of the new line, but a
    plain `in` on the whole text would still be looser than needed.
    """
    return path.exists() and any(line.strip() == OLD_TMUX_LINE for line in
                                 path.read_text(errors="replace").splitlines())


def swap_old_tmux_line(path: Path, ctx: Context) -> bool:
    """Puts the Termux-only tmux line where the old one was; extra copies go.

    Whether `path` had the old line (and so has the new one now).
    """
    if not old_tmux_line_in(path):
        return False
    print(f"  {path}: the tmux line, Termux's shells only")
    if ctx.dry_run:
        return True
    lines = path.read_text(errors="replace").splitlines(keepends=True)
    seen = any(line.strip() == TMUX_LINES[1] for line in lines)
    kept: list[str] = []
    for line in lines:
        if line.strip() != OLD_TMUX_LINE:
            kept.append(line)
        elif not seen:
            kept.append(TMUX_LINES[1] + "\n")
            seen = True
    path.write_text("".join(kept))
    return True


def zsh_is_login_shell() -> bool:
    """Whether new Termux sessions open in zsh.

    Termux's chsh links ~/.termux/shell to the shell's binary; with no link,
    the app opens bash.
    """
    link = HOME / ".termux" / "shell"
    return link.is_symlink() and Path(os.readlink(link)).name == "zsh"


def shell_done(_: Context) -> bool:
    def has(path: Path, line: str) -> bool:
        """Whether `path` exists and holds `line` somewhere."""
        return path.exists() and line in path.read_text(errors="replace")

    return (has(HOME / ".profile", PROFILE_LINE)
            and all(has(f, TMUX_LINES[1]) and not old_tmux_line_in(f)
                    for f in shell_files())
            and has(HOME / ".zshrc", ZSH_LINES[0])
            and (AUTOSUGGESTIONS / "zsh-autosuggestions.zsh").is_file()
            and zsh_is_login_shell())


def shell_run(ctx: Context) -> None:
    # The maestro of ~/.local/bin, at the end of the PATH: `bash -l` of a
    # native job reads ~/.profile (the maestro's CLAUDE.md).
    append_once(HOME / ".profile",
                ("# ~/.local/bin (setup-termux.py): the maestro", PROFILE_LINE), ctx)
    for startup in shell_files():
        if not swap_old_tmux_line(startup, ctx):
            append_once(startup, TMUX_LINES, ctx)
    # Once written, the block is the user's: only its first line is looked for.
    append_once(HOME / ".zshrc", ZSH_LINES, ctx, key=ZSH_LINES[0])
    if not ctx.dry_run:
        (HOME / ".local" / "bin").mkdir(parents=True, exist_ok=True)
    if not (AUTOSUGGESTIONS / "zsh-autosuggestions.zsh").is_file():
        if not ctx.dry_run:
            AUTOSUGGESTIONS.parent.mkdir(parents=True, exist_ok=True)
        ctx.run(["git", "clone", "--depth", "1", "--branch", AUTOSUGGESTIONS_TAG,
                 AUTOSUGGESTIONS_URL, str(AUTOSUGGESTIONS)])
        head = (quiet(["git", "-C", str(AUTOSUGGESTIONS), "rev-parse", "HEAD"]) or "").strip()
        if not ctx.dry_run and head != AUTOSUGGESTIONS_COMMIT:
            shutil.rmtree(AUTOSUGGESTIONS, ignore_errors=True)
            raise StepFailed(f"zsh-autosuggestions {AUTOSUGGESTIONS_TAG} is commit {head or '?'},"
                             f" not {AUTOSUGGESTIONS_COMMIT}: the clone was removed")
    # Last, with the ~/.zshrc in place: new Termux sessions open in zsh.
    if not zsh_is_login_shell():
        ctx.run(["chsh", "-s", "zsh"])


def github_done(_: Context) -> bool:
    return quiet(["gh", "auth", "status"]) is not None


def github_run(ctx: Context) -> None:
    # The private repositories and the LLVM artifact need the login.
    ctx.run(["gh", "auth", "login", "--hostname", "github.com", "--git-protocol",
             "https", "--web"])
    ctx.run(["gh", "auth", "setup-git"])


def container_done(ctx: Context) -> bool:
    return (ctx.rootfs / "etc" / "fedora-release").exists()


def container_run(ctx: Context) -> None:
    ctx.run(["proot-distro", "install", DISTRO])


def fedora_repos() -> tuple[str, ...]:
    """setup-fedora.py's REPOSITORIES, read from its text."""
    text = (REPO / "setup-fedora.py").read_text()
    found = re.search(r"REPOSITORIES: tuple\[str, \.\.\.\] = \(([^)]*)\)", text)
    return tuple(re.findall(r'"([^"]+)"', found.group(1))) if found else ()


# Termux's own clones (the user, 2026-12-13: "Clona os repos em uma pasta
# projects dentro da raiz do termux"): the same repositories as the
# container's, in ~/projects of native Termux.
TERMUX_PROJECTS = HOME / "projects"


def termux_repos_missing() -> list[str]:
    return [name for name in fedora_repos()
            if not (TERMUX_PROJECTS / name / ".git").exists()]


def projects_done(_: Context) -> bool:
    return bool(fedora_repos()) and not termux_repos_missing()


def projects_run(ctx: Context) -> None:
    if not fedora_repos():
        raise StepFailed("no repository list in setup-fedora.py")
    TERMUX_PROJECTS.mkdir(parents=True, exist_ok=True)
    # gh clones the private ones (claude-storage) with the user's login.
    logged_in = quiet(["gh", "auth", "status"]) is not None
    failed = [name for name in termux_repos_missing() if not ctx.run(
        ["gh", "repo", "clone", f"{GITHUB_OWNER}/{name}", name] if logged_in else
        ["git", "clone", f"https://github.com/{GITHUB_OWNER}/{name}", name],
        cwd=TERMUX_PROJECTS, check=False)]
    if failed:
        raise StepFailed(f"not cloned in {TERMUX_PROJECTS}: {', '.join(failed)}"
                         + ("" if logged_in else " (gh isn't logged in: the github step)"))


def fedora_done(ctx: Context) -> bool:
    return container_done(ctx) and all(
        (ctx.projects / name / ".git").exists() for name in fedora_repos()) and (
        ctx.rootfs / ctx.container_home.lstrip("/") / ".local" / "bin" / "maestro").exists()


def fedora_run(ctx: Context) -> None:
    if not container_done(ctx):
        raise StepFailed("no container yet (the container step)")
    if ctx.container_user != "root":
        # The user, made when missing, with no password (the user, 2026-12-14:
        # "Cria o usuario joao sem senha caso nao exista"), and sudo without
        # one, which setup-fedora.py's dnf and npm steps run through.
        user = shlex.quote(ctx.container_user)
        sudoers = shlex.quote(f"/etc/sudoers.d/{ctx.container_user}")
        ctx.in_container(
            f"(id {user} >/dev/null 2>&1 || {{ useradd -m {user} && usermod -p '' {user}; }})"
            " && (command -v sudo >/dev/null || dnf install -y sudo)"
            f" && echo {shlex.quote(f'{ctx.container_user} ALL=(ALL) NOPASSWD: ALL')}"
            f" > {sudoers} && chmod 440 {sudoers}", user="root")
    # setup-fedora.py from this checkout, copied into the container's /tmp.
    script = ctx.rootfs / "tmp" / "setup-fedora.py"
    print(f"  copy setup-fedora.py to {script}")
    if not ctx.dry_run:
        script.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy(REPO / "setup-fedora.py", script)
    ctx.in_container("command -v python3 >/dev/null || dnf install -y python3", user="root")
    ctx.in_container("python3 /tmp/setup-fedora.py --only packages", user="root")
    if ctx.container_user != "root":
        # zsh, which the packages just brought, as the user's login shell
        # (the one `proot-distro login --user` opens).
        ctx.in_container(f"usermod -s /usr/bin/zsh {shlex.quote(ctx.container_user)}",
                         user="root")
    # gh's login from Termux, through stdin (never on a command line).
    token = (quiet(["gh", "auth", "token"]) or "").strip()
    if token:
        ctx.in_container("gh auth status >/dev/null 2>&1 || "
                         "gh auth login --hostname github.com --git-protocol https "
                         "--with-token; gh auth setup-git", stdin=token + "\n")
    else:
        print("  gh isn't logged in here (the github step): private repositories won't clone")
    ctx.in_container("python3 /tmp/setup-fedora.py")


def native_done(ctx: Context) -> bool:
    link = ctx.rootfs / "usr" / "local" / "bin" / "native"
    return (PREFIX / "bin" / "native").exists() and link.is_symlink()


def native_run(ctx: Context) -> None:
    # The maestro's native/: a CMake project of its own, nothing from vcpkg.
    source = container_repo(ctx, "maestro-build") / "native"
    if not (source / "CMakeLists.txt").exists():
        raise StepFailed(f"no {source} (the fedora step clones the maestro; native/ "
                         "is in its main since the PR that brought it)")
    build = CACHE / "native"
    ctx.run(["cmake", "-S", str(source), "-B", str(build), "-G", "Ninja",
             f"-DNATIVE_ROOTFS={ctx.rootfs}"])
    ctx.run(["cmake", "--build", str(build)])
    ctx.run(["cmake", "--install", str(build), "--prefix", str(PREFIX)])
    # The container runs Termux's binary by the same path (proot shows /data).
    link = ctx.rootfs / "usr" / "local" / "bin" / "native"
    print(f"  {link} -> {PREFIX / 'bin' / 'native'}")
    if not ctx.dry_run and container_done(ctx):
        link.parent.mkdir(parents=True, exist_ok=True)
        link.unlink(missing_ok=True)
        link.symlink_to(PREFIX / "bin" / "native")


def llvm_done(_: Context) -> bool:
    return (HOME / f"llvm-{LLVM_MAJOR}" / "bin" / "clang").exists()


def llvm_run(ctx: Context) -> None:
    name = f"llvm-aarch64-{ctx.llvm_run}"
    debs = HOME / "llvm-debs" / name
    if not ctx.run(["gh", "run", "download", ctx.llvm_run, "-R",
                    f"{GITHUB_OWNER}/termux-llvm", "-n", name, "-D", str(debs)],
                   check=False):
        raise StepFailed(
            f"the artifact of run {ctx.llvm_run} didn't download (it lasts 30 days): "
            "run JoaoRoch4/termux-llvm's build.yml again (its README) and pass "
            "--llvm-run <new run>")
    extract = CACHE / "extract.sh"
    extract.parent.mkdir(parents=True, exist_ok=True)
    ctx.run(["sh", "-c", f"gh api repos/{GITHUB_OWNER}/termux-llvm/contents/extract.sh "
             f"-H 'Accept: application/vnd.github.raw' > {shlex.quote(str(extract))}"])
    ctx.run(["bash", str(extract), str(debs)])


def vcpkg_commit() -> str:
    return (REPO / ".github" / "vcpkg-commit").read_text().strip()


TRIPLETS = ("arm64-termux.cmake", "termux-toolchain.cmake")


def vcpkg_done(_: Context) -> bool:
    vcpkg = HOME / "vcpkg"
    head = quiet(["git", "-C", str(vcpkg), "rev-parse", "HEAD"])
    triplets = HOME / "vcpkg-triplets"
    return (head is not None and head.strip() == vcpkg_commit()
            and quiet([str(vcpkg / "vcpkg"), "version"]) is not None
            and all((triplets / t).exists()
                    and (triplets / t).read_bytes() == (REPO / "triplets" / t).read_bytes()
                    for t in TRIPLETS))


def vcpkg_run(ctx: Context) -> None:
    vcpkg = HOME / "vcpkg"
    commit = vcpkg_commit()
    if not (vcpkg / ".git").exists():
        ctx.run(["git", "clone", "https://github.com/microsoft/vcpkg", str(vcpkg)])
    ctx.run(["git", "-C", str(vcpkg), "fetch", "origin"])
    ctx.run(["git", "-C", str(vcpkg), "checkout", "--detach", commit])
    # vcpkg's own binaries are for glibc: the tool is built from source, at
    # the release this vcpkg commit names.
    if quiet([str(vcpkg / "vcpkg"), "version"]) is None:
        metadata = (vcpkg / "scripts" / "vcpkg-tool-metadata.txt")
        tag = "unknown"
        if metadata.exists() and (found := re.search(
                r"VCPKG_TOOL_RELEASE_TAG=(\S+)", metadata.read_text())):
            tag = found.group(1)
        source = CACHE / f"vcpkg-tool-{tag}"
        if not (source / ".git").exists():
            ctx.run(["git", "clone", "--depth", "1", "--branch", tag,
                     "https://github.com/microsoft/vcpkg-tool", str(source)])
        build = source / "build"
        ctx.run(["cmake", "-S", str(source), "-B", str(build), "-G", "Ninja",
                 "-DCMAKE_BUILD_TYPE=Release", "-DBUILD_TESTING=OFF",
                 "-DVCPKG_DEVELOPMENT_WARNINGS=OFF", "-DVCPKG_WARNINGS_AS_ERRORS=OFF"])
        ctx.run(["cmake", "--build", str(build), "--target", "vcpkg"])
        if not ctx.dry_run:
            shutil.copy2(build / "vcpkg", vcpkg / "vcpkg")
    # The host triplet: byte-identical copies of the OwlView's (and the
    # maestro's) triplets/, or every port's ABI hash changes.
    triplets = HOME / "vcpkg-triplets"
    for name in TRIPLETS:
        print(f"  {triplets / name}")
        if not ctx.dry_run:
            triplets.mkdir(parents=True, exist_ok=True)
            shutil.copy2(REPO / "triplets" / name, triplets / name)


def java_home() -> Path:
    return PREFIX / "lib" / "jvm" / "java-25-openjdk"


def sdk_done(_: Context) -> bool:
    return (NDK / "source.properties").exists() and all(
        (SDK / p.replace(";", "/")).is_dir() for p in SDK_PACKAGES)


def sdk_run(ctx: Context) -> None:
    latest = SDK / "cmdline-tools" / "latest"
    if not (latest / "bin" / "sdkmanager").exists():
        archive = CACHE / CMDLINE_TOOLS_ZIP
        if not archive.exists() and not ctx.dry_run:
            download(f"https://dl.google.com/android/repository/{CMDLINE_TOOLS_ZIP}",
                     archive, CMDLINE_TOOLS_SHA1)
        with tempfile.TemporaryDirectory() as scratch:
            ctx.run(["unzip", "-q", str(archive), "-d", scratch])
            print(f"  cmdline-tools -> {latest}")
            if not ctx.dry_run:
                latest.parent.mkdir(parents=True, exist_ok=True)
                shutil.rmtree(latest, ignore_errors=True)
                shutil.move(str(Path(scratch) / "cmdline-tools"), latest)
    sdkmanager = [str(latest / "bin" / "sdkmanager"), f"--sdk_root={SDK}"]
    env = {"JAVA_HOME": str(java_home())}
    ctx.run(sdkmanager + ["--licenses"], env=env, stdin="y\n" * 20)
    ctx.run(sdkmanager + list(SDK_PACKAGES), env=env)


def wrapper_llvm() -> str | None:
    """The LLVM the NDK's clang wrapper runs, from its `# llvm:` line."""
    for wrapper in (NDK / "toolchains" / "llvm" / "prebuilt" / "linux-x86_64" / "bin").glob(
            "clang-[0-9]*"):
        found = re.search(r"^# llvm: (.+)$", wrapper.read_text(errors="replace"), re.M)
        return found.group(1) if found else None
    return None


def ndk_done(_: Context) -> bool:
    llvm = newest_llvm()
    return llvm is not None and wrapper_llvm() == str(llvm)


def ndk_run(ctx: Context) -> None:
    if not (NDK / "source.properties").exists():
        raise StepFailed("no NDK yet (the sdk step)")
    if newest_llvm() is None:
        raise StepFailed(f"no ~/llvm-{LLVM_MAJOR} yet (the llvm step)")
    patch = SDK / "termux-patch-ndk.sh"
    print(f"  {patch}")
    if not ctx.dry_run:
        shutil.copy2(TOOLS / "termux-patch-ndk.sh", patch)
    ctx.run(["sh", str(patch), str(NDK)])


def stamp_of(url: str) -> str:
    """The `<version>-<build>-<date>` that prefixes a Qt archive's file name."""
    found = re.match(r"^[0-9.]+-[0-9]+-[0-9]+", url.rsplit("/", 1)[1])
    return found.group(0) if found else ""


def qt_android_dir(version: str) -> Path:
    return HOME / "Qt" / version / "android_arm64_v8a"


def qt_android_done(_: Context) -> bool:
    version = host_qt_version()
    return version is not None and (
        qt_android_dir(version) / ".setup-termux-done").exists()


def qt_android_run(ctx: Context) -> None:
    version = host_qt_version()
    if version is None:
        raise StepFailed("no Termux Qt (the packages step)")
    tag = version.replace(".", "")
    base = f"{QT_REPOSITORY}/qt6_{tag}/qt6_{tag}_arm64_v8a"
    updates = ElementTree.fromstring(read_url(f"{base}/Updates.xml"))
    wanted = {f"qt.qt6.{tag}.android_arm64_v8a": QT_MODULES,
              **{f"qt.qt6.{tag}.addons.{a}.android_arm64_v8a": (a,) for a in QT_ADDONS}}
    archives: list[str] = []
    for package in updates.findall("PackageUpdate"):
        name = package.findtext("Name")
        if name not in wanted:
            continue
        stamp = package.findtext("Version") or ""
        for archive in (package.findtext("DownloadableArchives") or "").split(","):
            archive = archive.strip()
            if archive and archive.split("-")[0] in wanted[name]:
                archives.append(f"{base}/{name}/{stamp}{archive}")
    found = sorted(url.rsplit(stamp_of(url), 1)[-1].split("-")[0] for url in archives)
    if found != sorted(QT_MODULES + QT_ADDONS):
        raise StepFailed(f"Qt {version} for Android: found {found} in {base}/Updates.xml")
    target = qt_android_dir(version)
    for url in archives:
        local = CACHE / "qt" / url.rsplit("/", 1)[1]
        if not ctx.dry_run and not local.exists():
            download(url, local, read_url(url + ".sha1").split()[0])
        ctx.run(["7z", "x", "-aos", f"-o{target}", str(local)])
    if not ctx.dry_run:
        (target / ".setup-termux-done").write_text(version + "\n")
    if (wanted_version := preset_qt_version()) and wanted_version != version:
        print(f"  WARNING: Termux's Qt is {version}, the `android` preset wants "
              f"{wanted_version}: change the preset's ~/Qt path (CLAUDE.md, "
              "\"Quando o Termux subir o Qt\")")


def deployqt_stamp() -> Path:
    return CACHE / "androiddeployqt.version"


def deployqt_done(_: Context) -> bool:
    version = host_qt_version()
    return (version is not None
            and (PREFIX / "lib" / "qt6" / "bin" / "androiddeployqt").exists()
            and deployqt_stamp().exists()
            and deployqt_stamp().read_text().strip() == version)


def deployqt_run(ctx: Context) -> None:
    version = host_qt_version()
    if version is None:
        raise StepFailed("no Termux Qt (the packages step)")
    # Only androiddeployqt's folder, the shared headers and the version file.
    source = CACHE / f"qtbase-{version}"
    if not (source / ".git").exists():
        ctx.run(["git", "clone", "--depth", "1", "--branch", f"v{version}",
                 "--filter=blob:none", "--sparse", "https://github.com/qt/qtbase",
                 str(source)])
        ctx.run(["git", "-C", str(source), "sparse-checkout", "set", "--no-cone",
                 "/.cmake.conf", "/src/tools/androiddeployqt/", "/src/tools/shared/"])
    build = CACHE / f"androiddeployqt-{version}"
    ctx.run(["cmake", "-S", str(TOOLS / "androiddeployqt"), "-B", str(build), "-G",
             "Ninja", f"-DQTBASE_DIR={source}"])
    ctx.run(["cmake", "--build", str(build)])
    ctx.run(["cmake", "--install", str(build), "--prefix", str(PREFIX)])
    if not ctx.dry_run:
        deployqt_stamp().write_text(version + "\n")


def gradle_file() -> Path:
    return HOME / ".gradle" / "gradle.properties"


def gradle_done(_: Context) -> bool:
    return gradle_file().exists() and AAPT2_LINE in gradle_file().read_text()


def gradle_run(ctx: Context) -> None:
    if not ctx.dry_run:
        gradle_file().parent.mkdir(parents=True, exist_ok=True)
    append_once(gradle_file(), ("# Termux's aapt2: the Maven one is x86_64 (setup-termux.py).",
                                AAPT2_LINE), ctx)


KEYS = HOME / ".android"


def keys_done(_: Context) -> bool:
    return all((KEYS / name).exists()
               for name in ("release.keystore", "release.pass", "debug.keystore"))


def keys_run(_: Context) -> None:
    # Never made here: a new release key means the app can never be updated
    # again; a new debug key, that .debug and .reldebug can't be updated
    # over (and the app is never uninstalled to get around that).
    missing = [n for n in ("release.keystore", "release.pass", "debug.keystore")
               if not (KEYS / n).exists()]
    raise StepFailed(
        f"missing in {KEYS}: {', '.join(missing)}. Copy them from your copy (the PC's "
        "~/.android, or a backup), e.g. through /sdcard/Download after "
        "`termux-setup-storage`:\n"
        f"    mkdir -p {KEYS} && cp /sdcard/Download/<file> {KEYS}/ && chmod 600 {KEYS}/*\n"
        "  then delete them from /sdcard/Download. A new key is never made here.")


def container_repo(ctx: Context, name: str) -> Path:
    return ctx.projects / name


# Where the maestro step leaves its proof: the maestro commit whose tests
# passed natively. The maestro's main takes a change only with that proof (its
# CLAUDE.md, rule 7); a source updated since then is proved again.
PROOF_FILE = "build-termux-tests/.native-proof"


def source_commit(source: Path) -> str:
    """The maestro clone's HEAD, or "" when git can't tell."""
    done = subprocess.run(["git", "-C", str(source), "rev-parse", "HEAD"],
                          capture_output=True, text=True, check=False)
    return done.stdout.strip() if done.returncode == 0 else ""


def maestro_done(ctx: Context) -> bool:
    source = container_repo(ctx, "maestro-build")
    proof = source / PROOF_FILE
    return ((HOME / ".local" / "bin" / "maestro").exists() and proof.exists()
            and proof.read_text().strip() == source_commit(source))


def maestro_run(ctx: Context) -> None:
    source = container_repo(ctx, "maestro-build")
    if not (source / "CMakePresets.json").exists():
        raise StepFailed(f"no {source} yet (the fedora step)")
    if newest_llvm() is None:
        raise StepFailed("no LLVM yet (the llvm step)")
    if not vcpkg_done(ctx):
        raise StepFailed("vcpkg isn't ready (the vcpkg step)")
    # The maestro's own chain (its CLAUDE.md, rule 5, as `maestro self test`):
    # the tests in their folder, then the program and its install, never an
    # install after a build or a test that failed. The first build compiles
    # the vcpkg libraries: long. The log is the proof the user can read.
    log = source / "logs" / "native-proof.log"
    log.parent.mkdir(parents=True, exist_ok=True)
    chain = ("cmake --preset termux-tests && cmake --build build-termux-tests -j 3 "
             "&& ctest --test-dir build-termux-tests -j 3 --no-tests=error "
             "&& cmake --preset termux && cmake --build build-termux -j 3 "
             "&& cmake --install build-termux")
    # bash's pipefail: the chain's exit, not tee's, decides the step.
    ctx.run(["bash", "-o", "pipefail", "-c", f"({chain}) 2>&1 | tee {shlex.quote(str(log))}"],
            cwd=source)
    if not ctx.dry_run:
        proof = source / PROOF_FILE
        proof.parent.mkdir(parents=True, exist_ok=True)
        proof.write_text(source_commit(source) + "\n")
        print(f"  the maestro's tests passed natively; log: {log}")


def apk_files(ctx: Context) -> list[Path]:
    return list((container_repo(ctx, "OwlView") / "build" / "build-no-op").glob(
        "android-build*/**/*.apk"))


def app_done(ctx: Context) -> bool:
    return bool(apk_files(ctx))


def app_run(ctx: Context) -> None:
    source = container_repo(ctx, "OwlView")
    needs = (("fedora", fedora_done), ("vcpkg", vcpkg_done), ("ndk", ndk_done),
             ("qt-android", qt_android_done), ("androiddeployqt", deployqt_done),
             ("gradle", gradle_done))
    if missing := [name for name, done in needs if not done(ctx)]:
        raise StepFailed(f"not ready: {', '.join(missing)}")
    # Only the build, as the root CLAUDE.md gives it; signing and installing
    # are the maestro's (`native maestro B -B` in the container).
    ctx.run(["sh", "-c", "cmake --preset android && cmake --build --preset android -j 3"],
            cwd=source)


@dataclasses.dataclass(frozen=True)
class Step:
    """One part of the setup: whether it is done, and how to do it."""

    name: str
    about: str
    done: Callable[[Context], bool]
    run: Callable[[Context], None]


STEPS: tuple[Step, ...] = (
    Step("packages", "Termux's packages (pkg)", packages_done, packages_run),
    Step("shell", "~/.local/bin on the PATH, the tmux session `ibh` (Termux only), "
         "zsh with completion as the login shell", shell_done, shell_run),
    Step("github", "gh logged in", github_done, github_run),
    Step("projects", "the repositories in ~/projects of Termux", projects_done, projects_run),
    Step("container", "the Fedora container (proot-distro)", container_done, container_run),
    Step("fedora", "setup-fedora.py in the container (repositories, packages, maestro, "
         "Claude Code)", fedora_done, fedora_run),
    Step("native", "`native`, in Termux and in the container", native_done, native_run),
    Step("llvm", f"~/llvm-{LLVM_MAJOR} from JoaoRoch4/termux-llvm", llvm_done, llvm_run),
    Step("vcpkg", "~/vcpkg at .github/vcpkg-commit, ~/vcpkg-triplets", vcpkg_done, vcpkg_run),
    Step("sdk", "the Android SDK, build-tools and NDK r30", sdk_done, sdk_run),
    Step("ndk", "the NDK patched for Termux and the newest ~/llvm-*", ndk_done, ndk_run),
    Step("qt-android", "Qt for Android, Termux's Qt version", qt_android_done, qt_android_run),
    Step("androiddeployqt", "androiddeployqt from qtbase", deployqt_done, deployqt_run),
    Step("gradle", "Gradle's aapt2 (Termux's)", gradle_done, gradle_run),
    Step("keys", "the signing keys (checked, never made)", keys_done, keys_run),
    Step("maestro", "the maestro: its tests, then the program, natively (presets "
         "termux-tests and termux)", maestro_done, maestro_run),
    Step("app", "the app, built natively (preset android)", app_done, app_run),
)

# What can't be set up from here: only reported.
REPORTED: tuple[tuple[str, Sequence[str], str], ...] = (
    ("rish", ["rish", "-c", "true"],
     "Shizuku's shell: Shizuku app → \"Use Shizuku in terminal apps\" → export, "
     "then put rish on the PATH"),
    ("adb", ["adb", "devices"],
     "pair once with `maestro pair <code> [port]` (Wireless debugging → pair with code)"),
)


def report() -> None:
    print("\nNot set up here:")
    for name, probe, about in REPORTED:
        state = "ok" if shutil.which(name) and quiet(probe) is not None else "missing"
        print(f"  {name:6} {state:8} {about}")
    print("  The maestro's project: in the container, `native maestro change proj -C "
          "~/projects/OwlView`, then `native maestro B -B` signs and installs.")


def chosen(names: str | None) -> set[str]:
    picked = {n.strip() for n in (names or "").split(",") if n.strip()}
    if unknown := picked - {s.name for s in STEPS}:
        sys.exit(f"unknown steps: {', '.join(sorted(unknown))} "
                 f"(the steps: {', '.join(s.name for s in STEPS)})")
    return picked


def main() -> int:
    parser = argparse.ArgumentParser(
        description="Sets up a new Termux for OwlView's work (run it in native Termux).")
    parser.add_argument("--only", help="these steps alone, comma-separated")
    parser.add_argument("--skip", help="every step but these, comma-separated")
    parser.add_argument("--dry-run", action="store_true", help="say what would run")
    parser.add_argument("--list", action="store_true", help="list the steps and which are done")
    parser.add_argument("--container-user", default=CONTAINER_USER,
                        help=f"the container's user (default {CONTAINER_USER}; made when "
                             "missing, with no password and sudo)")
    parser.add_argument("--llvm-run", default=LLVM_RUN,
                        help=f"the termux-llvm run to take the LLVM from (default {LLVM_RUN})")
    args = parser.parse_args()

    if Path("/etc/fedora-release").exists():
        sys.exit("this is the container: run setup-termux.py in native Termux "
                 "(setup-fedora.py is the container's)")
    ctx = Context(dry_run=args.dry_run, container_user=args.container_user,
                  llvm_run=args.llvm_run)
    only, skip = chosen(args.only), chosen(args.skip)
    steps = [s for s in STEPS if (not only or s.name in only) and s.name not in skip]
    CACHE.mkdir(parents=True, exist_ok=True)

    if args.list:
        for step in STEPS:
            print(f"{step.name:16} {'done' if step.done(ctx) else 'to do':6} {step.about}")
        report()
        return 0

    failed = []
    for step in steps:
        if step.done(ctx):
            print(f"== {step.name}: already done ({step.about})")
            continue
        print(f"== {step.name}: {step.about}", flush=True)
        try:
            step.run(ctx)
        except (StepFailed, OSError) as error:
            print(f"  FAILED: {error}", file=sys.stderr)
            failed.append(step.name)
    report()
    if failed:
        print(f"\nFailed: {', '.join(failed)}. Fix them and run the script again.",
              file=sys.stderr)
        return 1
    print("\nDone. Open a new Termux shell (it starts the tmux session `ibh`).")
    return 0


if __name__ == "__main__":
    sys.exit(main())
