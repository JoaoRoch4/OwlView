#!/usr/bin/env python3
"""Sets up OwlView to work on: the repositories it builds with, cloned beside
it, and the npm packages of the bridge's TypeScript (src/ts). The clangd database and the .qmlls.ini come from a build (the
maestro), which needs the Android toolchain; the proot's own setup
(packages, Python, the repositories) is setup-fedora.py.

Every step is idempotent: a run only does what is still missing, and
`--list` shows what that is. It never builds the app. setupProjects.py
(scripts/ of claude-termux-fedora) clones every project into a projects/
folder and calls each one's setup.py (the user, 2026-12-19: "Cria um
setup.py por projeto", "Dai chama todos").

  python3 setup.py            set up what is missing
  python3 setup.py --list     each step, done or not; changes nothing
  python3 setup.py --dry-run  the commands it would run
  python3 setup.py --only repos,npm:src/ts
  python3 setup.py --only vcpkg-tools   the vcpkg ports' programs (opt-in)
"""
from __future__ import annotations

import argparse
import os
import platform
import shlex
import shutil
import subprocess
import sys
from collections.abc import Callable, Sequence
from dataclasses import dataclass
from pathlib import Path

ROOT = Path(__file__).resolve().parent
"""The project's root: this file's folder, wherever it is called from."""


@dataclass(frozen=True)
class Command:
    """One program to run, and the folder it runs in."""

    argv: Sequence[str]
    cwd: Path = ROOT


@dataclass(frozen=True)
class Step:
    """One thing to set up: why it still has to run, and how."""

    name: str
    about: str
    pending: Callable[[], str | None]
    """The reason the step still has to run, or None when it is done."""
    commands: Callable[[], list[Command]]
    verify: bool = True
    """Check pending() again after the commands: a tool that says it
    worked but left the step undone still fails."""
    opt_in: bool = False
    """Runs only when --only names it: a slow step a plain run skips."""


def npm_pending(folder: Path) -> str | None:
    """Why `npm ci` still has to run in `folder`, or None.

    npm writes node_modules/.package-lock.json on every install, so a
    lock newer than it means the dependencies changed since.
    """
    lock = folder / "package-lock.json"
    stamp = folder / "node_modules" / ".package-lock.json"
    where = "" if folder == ROOT else f"{folder.relative_to(ROOT).as_posix()}/"
    if not stamp.exists():
        return f"{where}node_modules is missing"
    if stamp.stat().st_mtime < lock.stat().st_mtime:
        return f"{where}package-lock.json is newer than its node_modules"
    return None


def npm_ci(folder: Path) -> Step:
    """The npm dependencies of `folder`, exactly as its lock says."""
    if folder == ROOT:
        name, about = "npm", "the npm packages (npm ci)"
    else:
        where = folder.relative_to(ROOT).as_posix()
        name, about = f"npm:{where}", f"the npm packages of {where}/ (npm ci)"
    return Step(name, about,
                lambda: npm_pending(folder),
                lambda: [Command(["npm", "ci", "--no-audit", "--no-fund"], folder)])


REPOSITORIES: tuple[str, ...] = ("owl-stl", "Upper-Level-Vulkan", "maestro-build")
"""What OwlView builds with, cloned beside it (the user, 2026-12-22: "no
setup.py do owlview voce cria os outros repos"): the stl, whose checkout
cmake/owl.cmake reads when it has the commit; the vkl under it; and the
maestro, the build itself."""

GITHUB = "https://github.com/JoaoRoch4"


def repos_missing() -> list[str]:
    """The repositories not beside this one yet. One already there is left as
    it is, whatever its branch."""
    return [name for name in REPOSITORIES if not (ROOT.parent / name).exists()]


def repos_pending() -> str | None:
    """Why there is still something to clone, or None."""
    missing = repos_missing()
    return f"{', '.join(missing)} not in {ROOT.parent}" if missing else None


def repos_commands() -> list[Command]:
    """A clone of each one missing. Upper-Level-Vulkan is private: git asks the
    machine's credentials (gh auth setup-git)."""
    return [Command(["git", "clone", f"{GITHUB}/{name}.git", str(ROOT.parent / name)], ROOT.parent)
            for name in repos_missing()]


TOOLS: tuple[str, ...] = (
    "ktx[tools]",                                      # ktx create/extract/info/validate, toktx: the thumbnails' .ktx2
    "curl[tool]",
    "ffmpeg[ffmpeg,ffprobe]",                          # ports/ffmpeg, the app's own FFmpeg
    "libgit2[tools]",
    "libjpeg-turbo[tools]",                            # cjpeg, djpeg, jpegtran
    "libpng[tools]",
    "libwebp[cwebp,dwebp,gif2webp,img2webp]",
    "sqlite3[tool]",
)
"""The programs of the app's vcpkg ports, for the machine itself (the user,
2026-12-20: "Baixa todas as ferramentas no VC Package", the ktx's and every
port's). A classic-mode install of their own, beside the app's libraries:
asking the app's manifest for these features would change every port's ABI
hash and rebuild them on the phone and in the cloud."""


def vcpkg_root() -> Path | None:
    """The vcpkg checkout: $VCPKG_ROOT, then ~/vcpkg (Termux), then
    ~/.local/share/vcpkg (where the presets of the other projects look)."""
    places = [Path(os.environ["VCPKG_ROOT"])] if "VCPKG_ROOT" in os.environ else []
    places += [Path.home() / "vcpkg", Path.home() / ".local" / "share" / "vcpkg"]
    return next((place for place in places if (place / "vcpkg").is_file()), None)


def host_triplet() -> str:
    """This machine's triplet: Termux's own, else <arch>-linux."""
    if "com.termux" in os.environ.get("PREFIX", ""):
        return "arm64-termux"
    return {"x86_64": "x64-linux", "aarch64": "arm64-linux", "arm64": "arm64-linux"}.get(
        platform.machine(), f"{platform.machine()}-linux")


TOOLS_ROOT = ROOT / "build" / "vcpkg-tools"
"""Where the programs land: build/vcpkg-tools/<triplet>/tools/<port>/."""


def tools_pending() -> str | None:
    """Why the tools still have to be installed, or None: the stamp holds
    the list the last install got, so a longer list installs again."""
    if vcpkg_root() is None:
        return "no vcpkg ($VCPKG_ROOT, ~/vcpkg or ~/.local/share/vcpkg)"
    stamp = TOOLS_ROOT / f"{host_triplet()}.stamp"
    if not stamp.exists():
        return f"build/vcpkg-tools has no {host_triplet()} tools yet"
    if stamp.read_text(encoding="utf-8").split() != list(TOOLS):
        return "the list of tools changed"
    return None


def tools_commands() -> list[Command]:
    """`vcpkg install --classic` of TOOLS into build/vcpkg-tools, then the
    stamp (only reached when the install worked)."""
    root = vcpkg_root()
    vcpkg = str(root / "vcpkg") if root is not None else "vcpkg"
    stamp = TOOLS_ROOT / f"{host_triplet()}.stamp"
    write_stamp = ("import pathlib, sys; p = pathlib.Path(sys.argv[1]); "
                   "p.parent.mkdir(parents=True, exist_ok=True); p.write_text(' '.join(sys.argv[2:]) + '\\n')")
    return [
        Command([vcpkg, "install", "--classic", f"--triplet={host_triplet()}",
                 f"--x-install-root={TOOLS_ROOT}", f"--overlay-ports={ROOT / 'ports'}", *TOOLS]),
        Command([sys.executable, "-c", write_stamp, str(stamp), *TOOLS]),
    ]


def run_step(step: Step, dry_run: bool) -> bool:
    """Runs the step's commands in order; the first failure stops it."""
    for command in step.commands():
        try:
            where = command.cwd.relative_to(ROOT).as_posix()
        except ValueError:
            where = str(command.cwd)
        print(f"  $ {shlex.join(command.argv)}" + ("" if where == "." else f"   (in {where})"),
              flush=True)
        if dry_run:
            continue
        if shutil.which(command.argv[0]) is None and not Path(command.argv[0]).exists():
            print(f"  {command.argv[0]} is not installed", file=sys.stderr)
            return False
        if subprocess.run(command.argv, cwd=command.cwd, check=False).returncode != 0:
            return False
    if step.verify and not dry_run and (still := step.pending()) is not None:
        print(f"  still not done: {still}", file=sys.stderr)
        return False
    return True


def main(argv: Sequence[str] | None = None) -> int:
    """Runs the pending steps (or lists them); 1 when one failed."""
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0] if __doc__ else None)
    parser.add_argument("--list", action="store_true",
                        help="show each step and whether it is done; change nothing")
    parser.add_argument("--dry-run", action="store_true",
                        help="print the commands of the pending steps, run nothing")
    parser.add_argument("--only", metavar="STEPS",
                        help="comma-separated step names (see --list)")
    args = parser.parse_args(argv)
    names: set[str] = set(str(args.only).split(",")) if args.only else set()
    unknown = names - {step.name for step in STEPS}
    if unknown:
        parser.error(f"no step {', '.join(sorted(unknown))}; --list shows them")
    failed: list[str] = []
    for step in STEPS:
        if (names and step.name not in names) or (step.opt_in and step.name not in names):
            if step.opt_in and not names:
                print(f"skip  {step.name}: {step.about} (opt-in: --only {step.name})")
            continue
        reason = step.pending()
        if reason is None:
            print(f"ok    {step.name}: {step.about}")
            continue
        print(f"{'todo' if args.list else 'run'}  {step.name}: {step.about} ({reason})", flush=True)
        if not args.list and not run_step(step, bool(args.dry_run)):
            failed.append(step.name)
    if failed:
        print(f"{ROOT.name}: failed: {', '.join(failed)}", file=sys.stderr)
        return 1
    return 0


STEPS: tuple[Step, ...] = (
    Step("repos", f"{', '.join(REPOSITORIES)}, cloned beside this one", repos_pending, repos_commands),
    npm_ci(ROOT / "src" / "ts"),
    Step("vcpkg-tools", "the programs of the vcpkg ports (ktx, ffmpeg, cwebp...), in build/vcpkg-tools",
         tools_pending, tools_commands, opt_in=True),
)


if __name__ == "__main__":
    sys.exit(main())
