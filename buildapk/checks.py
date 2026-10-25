"""The checks of every build, and the readable outputs they can write."""

from __future__ import annotations

import argparse
import concurrent.futures
import hashlib
import json
import os
import re
import shlex
import shutil
import subprocess
import sys
import tempfile
import threading
from dataclasses import dataclass
from pathlib import Path
from typing import IO

from .common import (
    Failure, available_mb, capture, native_python, step, stream,
)
from .targets import Target


# The checks, on request (--check, or --check-only): every build ran them
# from the morning of 2026-10-25 (the user's rule then) until that afternoon,
# when the user made them an option ("coloca essas verificações por opção e
# não padrão": an -max build's 221 checks took longer than the build). And
# the readable outputs they can write. lint.py and cmake/checks.py until
# 2026-10-25, now here: they run in this process, already native.
#
# From <build>/compile_commands.json (a native build's, with its PCH), over
# the project's own files (src/; vendored and generated code stay out):
# clangd --check on every source and header (clangd infers a header's flags
# from a source; .clang-tidy's findings included), clang-tidy and
# clang-check --analyze on every source. Into <build>/lint/, when asked:
# --ast (clang-check -ast-dump as text: with the build's PCH it holds the
# file's own declarations, not the headers the PCH parsed, so it stays
# readable), --ir (-S -emit-llvm) and --asm (-S -fno-lto: with ThinLTO on, -S
# alone gives IR). Each result is kept in <build>/lint/state.json under a key
# of the command and the dates of the file, the project headers it includes
# (followed through theirs), .clang-tidy, .clangd and the database: what
# didn't change isn't run again, and the result is the same, only sooner.

CHECK_JOBS = 3  # Files at once at most (--jobs sets it).


# Free memory per file at once: with build-max's PCH clangd peaked at 400 MB,
# clang-tidy and clang-check at 625 (playersession.cpp, 2026-10-25). Three at
# once with Gradle's daemon still up had Android's lmkd kill Termux at the
# first checks of a 30-minute build that day.
CHECK_MEMORY_MB = 700


# Left to Android: lmkd starts killing before the memory runs out.
RESERVE_MB = 500


def check_jobs() -> int:
    """Files checked at once for the free memory: 1 to CHECK_JOBS."""
    return max(1, min(CHECK_JOBS,
                      (available_mb() - RESERVE_MB) // CHECK_MEMORY_MB))


def save_state(path: Path, state: dict[str, dict[str, object]]) -> None:
    """The results kept so far, written whole (a .part, then renamed)."""
    path.parent.mkdir(parents=True, exist_ok=True)
    part = path.with_name(path.name + ".part")
    part.write_text(json.dumps(state, indent=1, sort_keys=True))
    part.replace(path)


SOURCES = (".c", ".cc", ".cpp", ".cxx")


HEADERS = (".h", ".hh", ".hpp")


LAUNCHERS = {"ccache", "sccache"}


# Flags that take the next argument and only matter to the object file.
WITH_VALUE = {"-o", "-MT", "-MF", "-MQ"}


ALONE = {"-c", "-MD", "-MMD"}


INCLUDE = re.compile(r'^\s*#\s*include\s*"([^"]+)"', re.M)


# clangd --check: "E[12:34:56.789] [unused-includes] Line 23: …", and
# IncludeCleaner's "Failed to get an entry".
CLANGD_FINDING = re.compile(r"^E\[[^\]]*\] (\[[^\]]+\] Line \d+:.*|.*Failed to "
                            r"get an entry.*)$", re.M)


# clang-tidy and the analyzer: "path:line:col: warning: … [check]".
COMPILER_FINDING = re.compile(r"^(\S+?:\d+:\d+: (?:warning|error): .*)$", re.M)


OUTPUTS = {"ast": ".txt", "ir": ".ll", "asm": ".s"}


@dataclass(frozen=True)
class Job:
    """One check or output for one file."""

    kind: str  # clangd, clang-tidy, clang-check, ast, ir or asm.
    path: str
    command: list[str]
    cwd: str | None  # None: a scratch dir (the analyzer leaves files).
    output: str | None  # The file its stdout goes to (ast, ir, asm).


class Sources:
    """The project's own sources in a build's compile database."""

    def __init__(self, build_dir: Path) -> None:
        # Real paths: a build configured through another way to this folder
        # (Termux's ~/fedora link to the rootfs) names its files by that one.
        self.build_dir = os.path.realpath(build_dir)
        self.source_dir = os.path.realpath(Path.cwd())
        self.src = os.path.join(self.source_dir, "src") + os.sep
        self.database = os.path.join(self.build_dir, "compile_commands.json")
        with open(self.database, encoding="utf-8") as f:
            entries: list[dict[str, str]] = json.load(f)
        self.entries: dict[str, dict[str, str]] = {}
        for entry in entries:
            path = os.path.realpath(os.path.join(entry["directory"],
                                                 entry["file"]))
            if path.startswith(self.src) and path.endswith(SOURCES):
                self.entries[path] = entry
        self.headers = sorted(
            os.path.join(root, name)
            for root, _, names in os.walk(self.src)
            for name in names if name.endswith(HEADERS))
        self.configs = [os.path.join(self.source_dir, name)
                        for name in (".clang-tidy", ".clangd")] + [self.database]
        self._includes: dict[str, list[str]] = {}

    def rel(self, path: str) -> str:
        return os.path.relpath(path, self.source_dir)

    def includes(self, path: str, seen: set[str] | None = None) -> set[str]:
        """The project headers path includes, followed through theirs."""
        seen = set() if seen is None else seen
        if path not in self._includes:
            try:
                text = Path(path).read_text(errors="replace")
            except OSError:
                text = ""
            found: list[str] = []
            for name in INCLUDE.findall(text):
                for base in (os.path.dirname(path), self.src):
                    candidate = os.path.normpath(os.path.join(base, name))
                    if os.path.exists(candidate):
                        found.append(candidate)
                        break
            self._includes[path] = found
        for header in self._includes[path]:
            if header not in seen:
                seen.add(header)
                self.includes(header, seen)
        return seen

    def key(self, job: Job) -> str:
        """What a result depends on, as one hash."""
        inputs = [job.path, *sorted(self.includes(job.path)), *self.configs]
        digest = hashlib.sha1(json.dumps(job.command).encode())
        for item in inputs:
            try:
                digest.update(f"{item}:{os.path.getmtime(item)}".encode())
            except OSError:
                digest.update(f"{item}:-".encode())
        return digest.hexdigest()

    def jobs(self, check: bool, outputs: list[str]) -> list[Job]:
        """Every check (when `check`) and output asked, file by file."""
        lint_dir = os.path.join(self.build_dir, "lint")
        work: list[Job] = []
        for path in sorted(self.entries):
            entry = self.entries[path]
            directory = entry["directory"]
            if check:
                work += [
                    Job("clangd", path,
                        ["clangd", f"--check={path}", "--check-locations=false",
                         f"--compile-commands-dir={self.build_dir}"],
                        directory, None),
                    # Without clang-analyzer-*: clang-check --analyze below
                    # runs that analyzer, and ignores NOLINT, which hid one
                    # finding from clang-tidy (2026-10-25); twice cost about
                    # a third of the checks' time.
                    Job("clang-tidy", path,
                        ["clang-tidy", "--quiet", "--checks=-clang-analyzer-*",
                         "-p", self.build_dir, path],
                        directory, None),
                    # The analyzer's report as text: no .plist files.
                    Job("clang-check", path,
                        ["clang-check", "--analyze", "-p", self.build_dir,
                         "--extra-arg=-Xclang",
                         "--extra-arg=-analyzer-output=text", path],
                        None, None),
                ]
            compile_args = without_output(object_command(entry))
            commands = {
                "ast": ["clang-check", "--ast-dump", "-p", self.build_dir,
                        "--extra-arg=-fno-color-diagnostics", path],
                "ir": [*compile_args, "-S", "-emit-llvm", "-o", "-"],
                "asm": [*compile_args, "-S", "-fno-lto", "-o", "-"],
            }
            for kind in outputs:
                out = os.path.join(lint_dir, kind,
                                   self.rel(path) + OUTPUTS[kind])
                work.append(Job(kind, path, commands[kind], directory, out))
        if check:
            work += [Job("clangd", path,
                         ["clangd", f"--check={path}", "--check-locations=false",
                          f"--compile-commands-dir={self.build_dir}"],
                         self.source_dir, None)
                     for path in self.headers]
        return work

    def findings(self, kind: str, code: int, printed: str) -> list[str]:
        """What a job found, as lines; [] when it found nothing."""
        if kind == "clangd":
            found = [m.group(1) for m in CLANGD_FINDING.finditer(printed)]
        elif kind in ("clang-tidy", "clang-check"):
            # Only the project's own files: Qt's headers are not ours to fix.
            found = [line for line in COMPILER_FINDING.findall(printed)
                     if os.path.abspath(line.split(":", 1)[0]).startswith(
                         self.src) or not line.startswith("/")]
        else:  # ast, ir, asm: an output, made or not.
            return [] if code == 0 else [f"{kind} failed:\n{printed.strip()}"]
        if code != 0 and not found:
            found = [f"{kind} exited with {code}"]
        return found


def object_command(entry: dict[str, str]) -> list[str]:
    """The entry's command as a list, without a launcher (ccache)."""
    args = (entry["arguments"] if "arguments" in entry
            else shlex.split(entry["command"]))
    if os.path.basename(args[0]) in LAUNCHERS:
        args = args[1:]
    return list(args)


def without_output(args: list[str]) -> list[str]:
    """The command less -c, -o <object> and the dependency file flags."""
    kept: list[str] = []
    skip = False
    for arg in args:
        if skip:
            skip = False
        elif arg in WITH_VALUE:
            skip = True
        elif arg not in ALONE:
            kept.append(arg)
    return kept


def checks_on(args: argparse.Namespace) -> bool:
    """Whether the checks run: asked for (--check, or --check-only), and not
    turned off (--no-check, for --check-only's outputs alone)."""
    return bool((args.check or args.check_only) and not args.no_check)


# The check tools running now, stopped at once when the run is (stop_jobs).
_running: set[subprocess.Popen[str]] = set()
_running_lock = threading.Lock()
_stopping = threading.Event()


def stop_jobs() -> None:
    """The run stops: no result of a tool cut short is kept, and the tools
    running end now, not after their minute or two."""
    _stopping.set()
    with _running_lock:
        for proc in _running:
            proc.terminate()


def _run(command: list[str], cwd: str,
         stdout: int | IO[str]) -> tuple[int, str, str]:
    """Runs a tool, known to stop_jobs() while it runs; returns its exit
    code, stdout (unless it went to a file) and stderr."""
    with subprocess.Popen(command, cwd=cwd, stdout=stdout,
                          stderr=subprocess.PIPE, text=True,
                          errors="replace") as proc:
        with _running_lock:
            _running.add(proc)
        try:
            out, err = proc.communicate()
        finally:
            with _running_lock:
                _running.discard(proc)
    return proc.returncode, out or "", err or ""


def run_job(job: Job, scratch: str) -> tuple[int, str]:
    """Runs a job; returns its exit code and what it printed (its stderr
    alone when its stdout went to the output file)."""
    cwd = job.cwd or scratch
    if job.output is None:
        code, out, err = _run(job.command, cwd, subprocess.PIPE)
        return code, out + err
    os.makedirs(os.path.dirname(job.output), exist_ok=True)
    part = job.output + ".part"
    with open(part, "w", encoding="utf-8") as sink:
        code, _, err = _run(job.command, cwd, sink)
    if code == 0:
        os.replace(part, job.output)
    else:
        os.remove(part)
    return code, err


def cpp_checks(build_dir: Path, check: bool, outputs: list[str], jobs: int,
               only: list[str], only_checks: bool) -> int:
    """The C++ checks and outputs; returns how many findings there were.
    `only` (parts of a path) narrows the outputs, and the checks too when
    `only_checks` (--check-only: nothing is installed after it)."""
    sources = Sources(build_dir)
    if not sources.entries:
        raise Failure(f"no source of {sources.src} in {sources.database}")
    state_path = Path(sources.build_dir, "lint", "state.json")
    try:
        state: dict[str, dict[str, object]] = json.loads(state_path.read_text())
    except (OSError, ValueError):
        state = {}

    def wanted(job: Job) -> bool:
        narrowed = job.output is not None or only_checks
        return not (only and narrowed) or any(text in job.path for text in only)

    work = [job for job in sources.jobs(check, outputs) if wanted(job)]
    results: dict[str, list[str]] = {}
    todo: list[tuple[str, Job, str]] = []
    for job in work:
        name = f"{job.kind}:{sources.rel(job.path)}"
        key = sources.key(job)
        kept = state.get(name)
        if (kept and kept.get("key") == key and
                (job.output is None or os.path.exists(job.output))):
            found = kept.get("found")
            results[name] = [str(line) for line in found] if isinstance(
                found, list) else []
        else:
            todo.append((name, job, key))
    print(f"checks: {len(todo)} to do, {len(work) - len(todo)} unchanged, "
          f"{jobs} at once ({available_mb()} MB free)", flush=True)

    lock = threading.Lock()

    def one(item: tuple[str, Job, str]) -> tuple[str, list[str]]:
        name, job, key = item
        with tempfile.TemporaryDirectory() as scratch:
            code, printed = run_job(job, scratch)
        # Cut short (the run stopping; or a tool killed by a signal, as the
        # group's SIGTERM can reach it before the handler marks the stop, or
        # lmkd): no result to keep, which would read "exited with -15".
        if _stopping.is_set() or code < 0:
            raise KeyboardInterrupt
        found = sources.findings(job.kind, code, printed)
        # Kept at once: a run killed midway (lmkd) loses only the files
        # under way, not every result before them.
        with lock:
            state[name] = {"key": key, "found": found}
            save_state(state_path, state)
        return name, found

    with concurrent.futures.ThreadPoolExecutor(jobs) as pool:
        try:
            for n, (name, found) in enumerate(pool.map(one, todo), 1):
                results[name] = found
                mark = "ok" if not found else f"{len(found)} found"
                print(f"[{n}/{len(todo)}] {name}: {mark}", flush=True)
        except BaseException:
            # Stopped (Ctrl+C, a SIGTERM): map drops what hasn't started,
            # and the tools under way end now instead of being waited for.
            stop_jobs()
            raise

    save_state(state_path, state)

    total: dict[str, int] = {}
    for name in sorted(results):
        if found := results[name]:
            kind = name.split(":", 1)[0]
            total[kind] = total.get(kind, 0) + len(found)
            print(f"\n{name}:")
            for line in found:
                print(f"  {line}")
    summary = ", ".join(f"{kind} {count}" for kind, count in sorted(total.items()))
    print(f"\nchecks: {summary or 'nothing found'}")
    for kind in outputs:
        print(f"  {kind}: {Path(sources.build_dir, 'lint', kind, 'src')}")
    return sum(total.values())


def python_wanted(args: argparse.Namespace) -> bool:
    """pyright runs unless --check-only --only names no .py file."""
    return not (args.check_only and args.only and
                not any(".py" in text for text in args.only))


def pyright_check(args: argparse.Namespace) -> None:
    """pyright in strict mode (pyrightconfig.json: typeCheckingMode strict,
    2026-10-25, the user's request) on the project's Python, buildApk.py and
    cmake/*.py; a finding stops the run before the worker starts. The
    front's step, since pyright is the container's (Termux has none): a run
    started natively notes that and goes on."""
    if (not checks_on(args) or args.unfreeze or not python_wanted(args) or
            not Path("pyrightconfig.json").exists()):
        return
    if shutil.which("pyright") is None:
        print("\n(pyright: none on this side, Termux's; a run started in the "
              "container checks the Python)")
        return
    with step("pyright (strict)"):
        if stream(["pyright"])[0] != 0:
            raise Failure("pyright found something (above): fix it, or "
                          "build without --check")


def qml_wanted(args: argparse.Namespace) -> bool:
    """qmllint runs unless --check-only --only names no .qml file."""
    return not (args.check_only and args.only and
                not any(".qml" in text for text in args.only))


def lint(args: argparse.Namespace, target: Target) -> None:
    """The checks on the build just made: qmllint (any warning fails, an
    untyped binding too, but its "can be shadowed" notes), then the C++
    ones; a finding stops the run before anything is installed. --ast,
    --ir, --asm and --doc go along."""
    check = checks_on(args)
    outputs = [kind for kind in OUTPUTS if getattr(args, kind)]
    if not check and not outputs and not args.doc:
        return
    if not (target.build_dir / "compile_commands.json").exists():
        raise Failure(f"no {target.build_dir}/compile_commands.json: build "
                      "it first (without --check-only)")
    failed: list[str] = []
    # A project with QML has its lint settings at the root (.qmllint.ini).
    if check and Path(".qmllint.ini").exists() and qml_wanted(args):
        with step("qmllint"):
            # The target fails on any warning (.qmllint.ini's MaxWarnings=0);
            # -k 0 lints every module, and qmllint_check.py decides.
            capture(["cmake", "--build", str(target.build_dir), "--target",
                     "all_qmllint_json", "--", "-k", "0"], timeout=1800)
            if stream([native_python(), "cmake/qmllint_check.py",
                       str(target.build_dir), "."])[0] != 0:
                failed.append("qmllint")
    if check or outputs:
        with step("C++ checks" if check else "C++ outputs"):
            if cpp_checks(target.build_dir, check, outputs,
                          args.jobs or check_jobs(), args.only,
                          args.check_only):
                failed.append("the C++ checks")
    if args.doc:
        with step("doc (Doxygen)"):
            out = (target.build_dir / "doc").resolve()
            out.mkdir(parents=True, exist_ok=True)
            if stream(["env", f"DOC_OUT={out}", "doxygen", "Doxyfile"])[0]:
                failed.append("Doxygen")
            print(f"    {out}/html/index.html")
    if failed:
        raise Failure(f"{' and '.join(failed)} found something (above): fix "
                      "it, or build without --check")
