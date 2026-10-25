#!/usr/bin/env python3
"""Checks the app's QML and C++ on a native build, and writes what is asked.

Steps, each timed, over a build dir's compile database and QML modules (the
APK's build/ by default; buildApk.py passes the one it just built):
  qmllint      the all_qmllint_json target, then cmake/qmllint_check.py: any
               warning fails, an untyped binding too (.qmllint.ini turns the
               compiler category on), but qmllint's "can be shadowed" notes;
               only in a project with QML (a .qmllint.ini at the root): the
               same lint.py serves C++-only projects (~/PhoneProject);
  C++          cmake/checks.py: clangd --check on every source and header,
               clang-tidy and clang-check --analyze (Clang's static analyzer)
               on every source; only what changed since is checked again;
  --ast        each source's AST, as text: <build>/lint/ast/src/<file>.txt;
  --ir         its LLVM IR: <build>/lint/ir/src/<file>.ll;
  --asm        its assembly: <build>/lint/asm/src/<file>.s;
  --doc        the C++ API by Doxygen (Doxyfile): <build>/doc/html/index.html.
--no-check skips the qmllint and C++ steps, for the outputs alone. Exits 1
when a check found something; buildApk.py then installs nothing.

It runs in native Termux (Termux's clang, clangd, clang-tidy, clang-check,
qmllint and doxygen; the PCH loads only in the compiler that made it).
Started in the container, it runs itself again through `native`.

Usage: ./lint.py [--build DIR] [--no-check] [--ast] [--ir] [--asm] [--doc]
                 [--jobs N]
"""

from __future__ import annotations

import argparse
import os
import shutil
import subprocess
import sys
import time
from pathlib import Path

PREFIX = "/data/data/com.termux/files/usr"


def running_natively() -> bool:
    """Whether this is Termux's Python rather than the container's."""
    return sys.prefix.startswith(PREFIX)


def timed(name: str, command: list[str], env: dict[str, str] | None = None) -> bool:
    """Runs command, its output as it comes; True when it succeeded."""
    print(f"\n==> {name}", flush=True)
    start = time.monotonic()
    code = subprocess.run(command, env=env).returncode
    print(f"<== {name}: {'ok' if code == 0 else 'failed'} "
          f"({time.monotonic() - start:.0f} s)", flush=True)
    return code == 0


def main() -> int:
    parser = argparse.ArgumentParser(
        description="Check the QML and C++ of a native build; write its ASTs, "
        "IR, assembly or API docs.")
    parser.add_argument("--build", default="build",
                        help="the build dir (default build/, the APK's)")
    parser.add_argument("--no-check", action="store_true",
                        help="skip qmllint and the C++ checks")
    parser.add_argument("--ast", action="store_true",
                        help="each source's AST as text, in <build>/lint/ast/")
    parser.add_argument("--ir", action="store_true",
                        help="each source's LLVM IR, in <build>/lint/ir/")
    parser.add_argument("--asm", action="store_true",
                        help="each source's assembly, in <build>/lint/asm/")
    parser.add_argument("--doc", action="store_true",
                        help="the C++ API by Doxygen, in <build>/doc/html/")
    parser.add_argument("--jobs", type=int, default=3,
                        help="files at once (default 3: lmkd, see ~/CLAUDE.md)")
    args = parser.parse_args()

    os.chdir(Path(__file__).resolve().parent)
    if not running_natively():
        if shutil.which("native") is None:
            print("lint: `native` is not on PATH (see ~/native-run)",
                  file=sys.stderr)
            return 1
        sys.stdout.flush()
        os.execvp("native", ["native", "python3", "lint.py", *sys.argv[1:]])
    # A job started by `native` has the container's PATH first.
    os.environ["PATH"] = os.pathsep.join(
        [f"{PREFIX}/bin", f"{PREFIX}/lib/qt6/bin", "/system/bin",
         os.environ.get("PATH", "")])

    build = Path(args.build)
    if not (build / "compile_commands.json").exists():
        print(f"lint: no {build}/compile_commands.json: configure and build "
              "it first (./buildApk.py, or cmake --preset …)", file=sys.stderr)
        return 1
    start = time.monotonic()
    ok = True
    # A project with QML has its lint settings at the root (.qmllint.ini);
    # one without (a CLI) skips the step.
    if not args.no_check and Path(".qmllint.ini").exists():
        # The target fails on any warning (.qmllint.ini's MaxWarnings=0);
        # -k 0 lints every module, and qmllint_check.py decides.
        subprocess.run(["cmake", "--build", str(build), "--target",
                        "all_qmllint_json", "--", "-k", "0"],
                       stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        ok = timed("qmllint", [sys.executable, "cmake/qmllint_check.py",
                               str(build), "."]) and ok
    outputs = [f"--{name}" for name in ("ast", "ir", "asm") if getattr(args, name)]
    if not args.no_check or outputs:
        command = [sys.executable, "cmake/checks.py", str(build), ".",
                   "--jobs", str(args.jobs), *outputs]
        if args.no_check:
            command.append("--no-check")
        ok = timed("C++" if not args.no_check else "outputs", command) and ok
    if args.doc:
        out = build / "doc"
        out.mkdir(parents=True, exist_ok=True)
        ok = timed("doc (Doxygen)", ["doxygen", "Doxyfile"],
                   env={**os.environ, "DOC_OUT": str(out.resolve())}) and ok
        print(f"    {out.resolve()}/html/index.html")
    print(f"\nlint: {'passed' if ok else 'FAILED'} in "
          f"{time.monotonic() - start:.0f} s")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
