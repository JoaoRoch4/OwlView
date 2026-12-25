#!/usr/bin/env python3
# SPDX-License-Identifier: BSD-3-Clause
"""Sets up a new Fedora container (proot-distro, in Termux) for OwlView's work.

The user's request of 2026-12-10: "faça um setup-fedora.py para um novo
container no proot". The container is where the projects are edited and read,
where Claude Code and the MCP servers run, and where the maestro's menu runs;
the builds run in native Termux (`native maestro …`), which this script can't
set up, so it only says whether `native` and `rish` answer.

Every step checks first and does nothing when its work is already there, so
the script can run again at any time (after a dnf upgrade, a new project).

    ./setup-fedora.py                 everything
    ./setup-fedora.py --list          the steps, and which are done
    ./setup-fedora.py --dry-run       what it would run, running nothing
    ./setup-fedora.py --only repos,npm
    ./setup-fedora.py --skip claude

Run it as the user who works in the container (the projects go to that user's
home); dnf runs through sudo when that user isn't root. Standard library only,
but Fedora's container image comes without Python (dnf5 is C++), so a new
container needs it first:

    dnf install -y python3 && ./setup-fedora.py

Tried on 2026-12-10 in a Fedora 44 rootfs (x86_64, chroot): every package
installs; the maestro step only runs on aarch64, the phone's.
"""

from __future__ import annotations

import argparse
import dataclasses
import os
import platform
import re
import shlex
import shutil
import subprocess
import sys
import tempfile
from collections.abc import Callable, Sequence
from pathlib import Path

# Fedora's packages, by what they are for. The names were checked on
# mdapi.fedoraproject.org (rawhide) on 2026-12-10.
PACKAGES: tuple[tuple[str, tuple[str, ...]], ...] = (
    ("the shell and everyday tools",
     ("git", "git-lfs", "gh", "zsh", "zsh-autosuggestions", "tmux", "jq", "ripgrep",
      "fd-find", "curl", "unzip", "zstd", "which", "procps-ng", "findutils",
      "diffutils")),
    # Fedora's clang (23 from Fedora 45 on, 22 in 44): clangd for the editor,
    # the maestro's `fedora` preset, clang-format and clang-tidy for the C++.
    ("C++: the compiler, the build and clangd",
     ("clang", "clang-tools-extra", "llvm", "lld", "cmake", "ninja-build",
      "ccache", "sqlite", "sqlite-devel", "openssl-devel")),
    # The desktop Qt of the same version as the phone's, for lupdate/lrelease
    # (`/usr/lib64/qt6/bin`), qmlls and qmllint, and Qt's headers for clangd.
    ("Qt: translations, qmlls and qmllint",
     ("qt6-qtbase-devel", "qt6-qtdeclarative-devel", "qt6-linguist",
      "qt6-qttools-devel", "qt6-qtlanguageserver")),
    # The docmcp's index without `native` (Doxygen's XML).
    ("the code's documentation", ("doxygen", "graphviz")),
    # Node 26 as `node` and `npm` (src/ts of OwlView and of the maestro, the
    # Image Board Helper; Node 24 until 2026-12-13, the user: "Bota o node
    # 26"); Fedora's plain `nodejs` is an older major. A newer Node already
    # installed counts (NODE_GROUP below): each nodejs<N>-bin provides `node`,
    # and dnf refuses two of them together.
    ("Node 26", ("nodejs26", "nodejs26-bin", "nodejs26-npm-bin")),
    # The MCP servers run on uv's Python (buildmcp asks for 3.15).
    ("Python for the MCP servers", ("python3", "uv")),
    # adb with mDNS (the Fedora server on port 5038 finds the wireless
    # debugging port, which Termux's adb can't).
    ("the phone", ("android-tools",)),
    # The app on a virtual screen, with Mesa's software OpenGL (x11.sh).
    ("X11 and OpenGL without a GPU",
     ("xorg-x11-server-Xvfb", "xdotool", "ImageMagick", "mesa-dri-drivers",
      "glx-utils", "ffmpeg-free")),
)

# The group of PACKAGES that a newer Node already installed stands for.
NODE_GROUP = "Node 26"
NODE_MAJOR = 26

GITHUB_OWNER = "JoaoRoch4"
# The projects, cloned side by side: the maestro's .mcp.json reaches
# ../OwlView, and the maestro builds the remembered OwlView. Since 2026-12-12
# (the user, after formatting Termux: "clona todos esses repos") also the
# stl (owl-stl), the LLVM builds (termux-llvm), the file exchange
# (claude-storage, private: gh must be logged in) and Upper-Level-Vulkan.
REPOSITORIES: tuple[str, ...] = ("OwlView", "maestro-build", "ImageBoardHelper",
                                 "owl-stl", "termux-llvm", "claude-storage",
                                 "Upper-Level-Vulkan")
# The TypeScript packages that a project's tests and builds need installed.
NPM_FOLDERS: tuple[tuple[str, str], ...] = (
    ("OwlView", "src/ts"),
    ("maestro-build", "src/ts"),
    ("ImageBoardHelper", "."),
)
PYTHON_FOR_MCP = "3.15"
# The maestro the cloud builds for Linux (glibc, aarch64): the menu in the
# container. `native maestro` is the Termux one, built on the phone.
MAESTRO_REPO = f"{GITHUB_OWNER}/maestro-build"
MAESTRO_WORKFLOW = "maestro.yml"
MAESTRO_ARTIFACT = "maestro-linux-aarch64"
PATH_LINE = 'case ":$PATH:" in *":$HOME/.local/bin:"*) ;; *) PATH="$HOME/.local/bin:$PATH" ;; esac'
# Emscripten's SDK (the user, 2026-12-22: "instala o emsdk"), for C/C++ made
# into WebAssembly in the container (ImageBoardHelper's wasm/). Its tools are
# glibc builds, so the line loads it only outside native Termux, which has its
# own emcc (setup-termux.py's emscripten package).
EMSDK_REPO = "https://github.com/emscripten-core/emsdk.git"
EMSDK_LINE = ('if [ -z "$TERMUX_VERSION" ] && [ -s "$HOME/emsdk/emsdk_env.sh" ]; then '
              'export EMSDK_QUIET=1; source "$HOME/emsdk/emsdk_env.sh" > /dev/null; fi')


@dataclasses.dataclass
class Context:
    """What every step reads: where things go and whether to run anything."""

    home: Path
    projects: Path
    dry_run: bool

    @property
    def bin(self) -> Path:
        """`~/.local/bin`, where the maestro and Claude Code go."""
        return self.home / ".local" / "bin"

    def run(self, command: Sequence[str], cwd: Path | None = None,
            check: bool = True) -> bool:
        """Runs a command, echoing it first; in a dry run, only echoes it."""
        where = f" (in {cwd})" if cwd else ""
        print(f"  $ {shlex.join(command)}{where}", flush=True)
        if self.dry_run:
            return True
        try:
            done = subprocess.run(command, cwd=cwd, check=False)
        except OSError as error:
            raise StepFailed(f"`{command[0]}`: {error.strerror}") from error
        if check and done.returncode != 0:
            raise StepFailed(f"`{command[0]}` exited with {done.returncode}")
        return done.returncode == 0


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


def as_root(command: Sequence[str]) -> list[str]:
    """The command through sudo, unless the script already runs as root."""
    if os.geteuid() == 0:
        return list(command)
    if shutil.which("sudo") is None:
        raise StepFailed("not root and no sudo: run this step as root")
    return ["sudo", *command]


def all_packages() -> list[str]:
    """Every package of `PACKAGES`, in order."""
    return [name for _, names in PACKAGES for name in names]


# ---------------------------------------------------------------- the steps

def installed_node_major(listing: str | None) -> int | None:
    """The newest Node major among `nodejs<N>-bin` packages in rpm's listing."""
    majors = [int(found.group(1)) for line in (listing or "").splitlines()
              if (found := re.fullmatch(r"nodejs(\d+)-bin", line.strip()))]
    return max(majors, default=None)


def node_satisfied() -> bool:
    """Whether a Node of NODE_MAJOR or newer is already `node`."""
    major = installed_node_major(quiet(["rpm", "-qa", "--qf", "%{NAME}\\n", "nodejs*-bin"]))
    return major is not None and major >= NODE_MAJOR


def packages_missing(_: Context) -> list[str]:
    """The packages rpm doesn't know as installed."""
    skip = set(dict(PACKAGES)[NODE_GROUP]) if node_satisfied() else set()
    return [name for name in all_packages()
            if name not in skip and quiet(["rpm", "-q", "--quiet", name]) is None]


def packages_done(ctx: Context) -> bool:
    return shutil.which("rpm") is not None and not packages_missing(ctx)


def packages_run(ctx: Context) -> None:
    if shutil.which("dnf") is None:
        raise StepFailed("no dnf: this isn't a Fedora container")
    missing = packages_missing(ctx)
    for why, names in PACKAGES:
        wanted = [name for name in names if name in missing]
        if wanted:
            print(f"  {why}: {' '.join(wanted)}")
    # Weak dependencies would pull in a desktop's worth of packages.
    ctx.run(as_root(["dnf", "install", "-y", "--setopt=install_weak_deps=False",
                     *missing]))


def python_done(_: Context) -> bool:
    return quiet(["uv", "python", "find", PYTHON_FOR_MCP]) is not None


def python_run(ctx: Context) -> None:
    ctx.run(["uv", "python", "install", PYTHON_FOR_MCP])


def git_done(_: Context) -> bool:
    return quiet(["git", "config", "--global", "--get", "core.createObject"]) == "rename\n"


def git_run(ctx: Context) -> None:
    # git writes each object by hard-linking its temporary file, and proot
    # (link2symlink, which proot-distro turns on) fakes a hard link with a
    # symlink into the container's rootfs/.l2s: when the container was made
    # again on 2026-12-25, the objects written in it were gone. rename writes
    # plain files (the user, 2026-12-25: "põe o createObject"). Before the
    # repos step, so its clones already have them; ~/.gitconfig is the Termux
    # side's too.
    ctx.run(["git", "config", "--global", "core.createObject", "rename"])


def path_files(ctx: Context) -> list[Path]:
    """The shells' startup files: bash's and zsh's, the login shell."""
    return [ctx.home / ".bashrc", ctx.home / ".zshrc"]


def has_line(ctx: Context, line: str) -> bool:
    """Whether every startup file already holds line."""
    return all(f.exists() and line in f.read_text(errors="replace")
               for f in path_files(ctx))


def add_line(ctx: Context, comment: str, line: str) -> None:
    """Appends line, under a comment, to the startup files that lack it.

    Each file is read first, so a line the user moved elsewhere in it is not
    added again; a file that doesn't end in a newline gets one before.
    """
    for startup in path_files(ctx):
        text = startup.read_text(errors="replace") if startup.exists() else ""
        if line in text:
            continue
        print(f"  {comment} in {startup}")
        if not ctx.dry_run:
            with startup.open("a") as out:
                out.write(("\n" if text and not text.endswith("\n") else "")
                          + f"# {comment}\n" + line + "\n")


def path_done(ctx: Context) -> bool:
    return has_line(ctx, PATH_LINE)


def path_run(ctx: Context) -> None:
    add_line(ctx, "~/.local/bin (setup-fedora.py): the maestro, Claude Code", PATH_LINE)
    if not ctx.dry_run:
        ctx.bin.mkdir(parents=True, exist_ok=True)


def repos_missing(ctx: Context) -> list[str]:
    return [name for name in REPOSITORIES
            if not (ctx.projects / name / ".git").exists()]


def repos_done(ctx: Context) -> bool:
    return not repos_missing(ctx) and all(
        quiet(["git", "-C", str(ctx.projects / name), "config", "--get",
               "worktree.useRelativePaths"]) == "true\n"
        for name in REPOSITORIES)


def repos_run(ctx: Context) -> None:
    if not ctx.dry_run:
        ctx.projects.mkdir(parents=True, exist_ok=True)
    # gh clones the private ones with the user's login; git, the public ones.
    logged_in = quiet(["gh", "auth", "status"]) is not None
    failed = []
    for name in repos_missing(ctx):
        command = (["gh", "repo", "clone", f"{GITHUB_OWNER}/{name}", name]
                   if logged_in else
                   ["git", "clone", f"https://github.com/{GITHUB_OWNER}/{name}", name])
        if not ctx.run(command, cwd=ctx.projects, check=False):
            failed.append(name)
    for name in REPOSITORIES:
        if name in failed:
            continue
        # The Termux side sees the container's home by another path: an
        # absolute path in a worktree's .git breaks git there (CLAUDE.md of
        # the Image Board Helper, docs/qtmediaplayer.md).
        ctx.run(["git", "-C", str(ctx.projects / name), "config",
                 "worktree.useRelativePaths", "true"])
    if failed:
        hint = "" if logged_in else " (`gh auth login` first, for a private one)"
        raise StepFailed(f"not cloned: {', '.join(failed)}{hint}")


def npm_pending(ctx: Context) -> list[Path]:
    """The package folders with a lockfile and no node_modules yet."""
    folders = [ctx.projects / repo / sub for repo, sub in NPM_FOLDERS]
    return [f for f in folders
            if (f / "package-lock.json").exists() and not (f / "node_modules").exists()]


def npm_done(ctx: Context) -> bool:
    return not repos_missing(ctx) and not npm_pending(ctx)


def npm_run(ctx: Context) -> None:
    if shutil.which("npm") is None and not ctx.dry_run:
        raise StepFailed("no npm (the packages step installs Node 26)")
    if repos_missing(ctx):
        raise StepFailed("the repositories aren't all cloned (the repos step)")
    for folder in npm_pending(ctx):
        ctx.run(["npm", "ci", "--no-audit", "--no-fund"], cwd=folder)


def maestro_done(ctx: Context) -> bool:
    return (ctx.bin / "maestro").exists()


def maestro_run(ctx: Context) -> None:
    if platform.machine() != "aarch64":
        raise StepFailed(f"the cloud's maestro is for aarch64, not {platform.machine()}")
    run_id = quiet(["gh", "run", "list", "-R", MAESTRO_REPO, "-w", MAESTRO_WORKFLOW,
                    "--branch", "main", "--status", "success", "-L", "1",
                    "--json", "databaseId", "--jq", ".[0].databaseId"])
    if not run_id or not run_id.strip():
        raise StepFailed("no green maestro.yml run on main (or gh isn't logged in)")
    with tempfile.TemporaryDirectory() as scratch:
        ctx.run(["gh", "run", "download", run_id.strip(), "-R", MAESTRO_REPO,
                 "-n", MAESTRO_ARTIFACT, "-D", scratch])
        if ctx.dry_run:
            return
        ctx.bin.mkdir(parents=True, exist_ok=True)
        # The zip loses the executable bit.
        target = ctx.bin / "maestro"
        shutil.move(str(Path(scratch) / "maestro"), target)
        target.chmod(0o755)
    print(f"  maestro from run {run_id.strip()} in {target}")


def claude_done(ctx: Context) -> bool:
    return shutil.which("claude") is not None or (ctx.bin / "claude").exists()


def claude_run(ctx: Context) -> None:
    # Claude Code's own installer (claude.ai/install.sh), into ~/.local/bin.
    ctx.run(["bash", "-o", "pipefail", "-c",
             "curl -fsSL https://claude.ai/install.sh | bash"])


def emsdk_dir(ctx: Context) -> Path:
    """`~/emsdk`, where the SDK's own script keeps every version it installs."""
    return ctx.home / "emsdk"


def emsdk_done(ctx: Context) -> bool:
    emcc = emsdk_dir(ctx) / "upstream" / "emscripten" / "emcc"
    return emcc.exists() and has_line(ctx, EMSDK_LINE)


def emsdk_run(ctx: Context) -> None:
    sdk = emsdk_dir(ctx)
    if not (sdk / "emsdk").exists():
        ctx.run(["git", "clone", "--depth", "1", EMSDK_REPO, str(sdk)])
    # latest: the newest release Emscripten tags (emsdk's own name for it).
    ctx.run(["./emsdk", "install", "latest"], cwd=sdk)
    ctx.run(["./emsdk", "activate", "latest"], cwd=sdk)
    add_line(ctx, "Emscripten's SDK (~/emsdk, setup-fedora.py) only in the container: "
             "its tools are glibc builds", EMSDK_LINE)


@dataclasses.dataclass(frozen=True)
class Step:
    """One part of the setup: whether it is done, and how to do it."""

    name: str
    about: str
    done: Callable[[Context], bool]
    run: Callable[[Context], None]


STEPS: tuple[Step, ...] = (
    Step("packages", "Fedora's packages (dnf)", packages_done, packages_run),
    Step("git", "core.createObject=rename in ~/.gitconfig (no hard links in proot)",
         git_done, git_run),
    Step("path", "~/.local/bin on the PATH of bash and zsh", path_done, path_run),
    Step("python", f"uv's Python {PYTHON_FOR_MCP} for the MCP servers",
         python_done, python_run),
    Step("repos", f"{', '.join(REPOSITORIES)} in the projects folder",
         repos_done, repos_run),
    Step("npm", "the TypeScript packages (npm ci)", npm_done, npm_run),
    Step("emsdk", "Emscripten's SDK in ~/emsdk, loaded by bash and zsh",
         emsdk_done, emsdk_run),
    Step("maestro", "the cloud's Linux maestro in ~/.local/bin", maestro_done,
         maestro_run),
    Step("claude", "Claude Code", claude_done, claude_run),
)

# What lives in native Termux, outside the container: only reported.
TERMUX_SIDE: tuple[tuple[str, Sequence[str], str], ...] = (
    ("native", ["native", "true"],
     "runs commands in native Termux (the builds); set up on the Termux side"),
    ("rish", ["rish", "-c", "true"],
     "Shizuku's shell (installs without adb); Shizuku must be running"),
)


def report_termux_side() -> None:
    print("\nThe Termux side (not set up here):")
    for name, probe, about in TERMUX_SIDE:
        state = ("ok" if shutil.which(name) and quiet(probe) is not None
                 else "missing" if not shutil.which(name) else "not answering")
        print(f"  {name:8} {state:14} {about}")


def chosen(names: str | None) -> set[str]:
    """The step names of an --only or --skip list."""
    picked = {n.strip() for n in (names or "").split(",") if n.strip()}
    unknown = picked - {s.name for s in STEPS}
    if unknown:
        sys.exit(f"unknown steps: {', '.join(sorted(unknown))} "
                 f"(the steps: {', '.join(s.name for s in STEPS)})")
    return picked


def main() -> int:
    parser = argparse.ArgumentParser(
        description="Sets up a new Fedora container in proot for OwlView's work.")
    parser.add_argument("--projects", type=Path, default=Path.home() / "projects",
                        help="where the repositories go (default: ~/projects)")
    parser.add_argument("--only", help="these steps alone, comma-separated")
    parser.add_argument("--skip", help="every step but these, comma-separated")
    parser.add_argument("--dry-run", action="store_true",
                        help="say what would run, running nothing")
    parser.add_argument("--list", action="store_true",
                        help="list the steps and which are done")
    args = parser.parse_args()

    ctx = Context(home=Path.home(), projects=args.projects.expanduser(),
                  dry_run=args.dry_run)
    only, skip = chosen(args.only), chosen(args.skip)
    steps = [s for s in STEPS
             if (not only or s.name in only) and s.name not in skip]

    if args.list:
        for step in STEPS:
            mark = "done" if step.done(ctx) else "to do"
            print(f"{step.name:9} {mark:6} {step.about}")
        report_termux_side()
        return 0

    failed = []
    for step in steps:
        if step.done(ctx):
            print(f"== {step.name}: already done ({step.about})")
            continue
        print(f"== {step.name}: {step.about}", flush=True)
        try:
            step.run(ctx)
        except StepFailed as error:
            print(f"  FAILED: {error}", file=sys.stderr)
            failed.append(step.name)
    report_termux_side()
    if failed:
        print(f"\nFailed: {', '.join(failed)}. Fix them and run the script again.",
              file=sys.stderr)
        return 1
    print("\nDone." + ("" if ctx.dry_run else
                       " Open a new shell (or `exec zsh`) for the PATH."))
    return 0


if __name__ == "__main__":
    sys.exit(main())
