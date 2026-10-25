#!/usr/bin/env python3
# SPDX-License-Identifier: BSD-3-Clause
"""The C++ checks of lint.sh, and the readable outputs it can write, per file.

  checks.py <build dir> <source dir> [--no-check] [--ast] [--ir] [--asm]
            [--only TEXT]...
            [--jobs N]

From <build dir>/compile_commands.json (a native build's, with its PCH), over
the project's own files (src/; vendored and generated code stay out):
- clangd --check on every source and header (clangd infers a header's flags
  from a source): no diagnostic may show, clang-tidy's included (.clang-tidy);
- clang-tidy on every source;
- clang-check --analyze (Clang's static analyzer) on every source;
and, when asked, into <build dir>/lint/:
- --ast: clang-check -ast-dump, as text (ast/src/<file>.txt). With the
  build's PCH the dump holds the file's own declarations, not the headers
  the PCH already parsed, so it stays readable;
- --ir: LLVM IR (ir/src/<file>.ll), the compile command with -S -emit-llvm;
- --asm: the assembly (asm/src/<file>.s), with -S -fno-lto (with ThinLTO on,
  -S alone would give IR).
Each result is kept (lint/state.json) under a key made of the command and the
dates of the file, of the project headers it includes (followed through
their own includes) and of .clang-tidy, .clangd and the database: a file
that didn't change, nor anything it reads, isn't checked again; the result
is the same, only sooner. Exits 1 when a check found something.
"""

import argparse
import concurrent.futures
import hashlib
import json
import os
import re
import shlex
import subprocess
import sys
import tempfile
import threading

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


def object_command(entry):
    """The entry's command as a list, without a launcher (ccache)."""
    args = entry.get("arguments") or shlex.split(entry["command"])
    if os.path.basename(args[0]) in LAUNCHERS:
        args = args[1:]
    return args


def without_output(args):
    """The command less -c, -o <object> and the dependency file flags."""
    kept, skip = [], False
    for arg in args:
        if skip:
            skip = False
        elif arg in WITH_VALUE:
            skip = True
        elif arg not in ALONE:
            kept.append(arg)
    return kept


class Project:
    def __init__(self, build_dir, source_dir):
        self.build_dir = os.path.abspath(build_dir)
        self.source_dir = os.path.abspath(source_dir)
        self.src = os.path.join(self.source_dir, "src") + os.sep
        self.database = os.path.join(self.build_dir, "compile_commands.json")
        with open(self.database) as f:
            entries = json.load(f)
        self.entries = {}
        for entry in entries:
            path = os.path.normpath(os.path.join(entry["directory"],
                                                 entry["file"]))
            if path.startswith(self.src) and path.endswith(SOURCES):
                self.entries[path] = entry
        self.headers = sorted(
            os.path.join(root, name)
            for root, _, names in os.walk(self.src)
            for name in names if name.endswith(HEADERS))
        self.configs = [os.path.join(self.source_dir, name)
                        for name in (".clang-tidy", ".clangd")] + [self.database]
        self._includes = {}

    def rel(self, path):
        return os.path.relpath(path, self.source_dir)

    def includes(self, path, seen=None):
        """The project headers path includes, followed through theirs."""
        seen = set() if seen is None else seen
        if path not in self._includes:
            try:
                text = open(path, errors="replace").read()
            except OSError:
                text = ""
            found = []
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

    def key(self, path, command):
        """What a result depends on, as one hash."""
        inputs = [path, *sorted(self.includes(path)), *self.configs]
        digest = hashlib.sha1(json.dumps(command).encode())
        for item in inputs:
            try:
                digest.update(f"{item}:{os.path.getmtime(item)}".encode())
            except OSError:
                digest.update(f"{item}:-".encode())
        return digest.hexdigest()


def run(command, cwd, output=None):
    """Runs command in cwd; its stdout to output when given. Returns
    (exit code, what it printed)."""
    if output:
        os.makedirs(os.path.dirname(output), exist_ok=True)
        with open(output + ".part", "w") as out:
            done = subprocess.run(command, cwd=cwd, stdout=out,
                                  stderr=subprocess.PIPE, text=True)
        if done.returncode == 0:
            os.replace(output + ".part", output)
        else:
            os.remove(output + ".part")
        return done.returncode, done.stderr
    done = subprocess.run(command, cwd=cwd, capture_output=True, text=True)
    return done.returncode, done.stdout + done.stderr


def jobs_for(project, args):
    """(kind, file, command, cwd, output) for every job asked."""
    lint = os.path.join(project.build_dir, "lint")
    work = []
    for path in sorted(project.entries):
        entry = project.entries[path]
        directory = entry["directory"]
        rel = project.rel(path)
        compile_args = without_output(object_command(entry))
        if not args.no_check:
            work.append(("clangd", path,
                         ["clangd", f"--check={path}", "--check-locations=false",
                          f"--compile-commands-dir={project.build_dir}"],
                         directory, None))
            work.append(("clang-tidy", path,
                         ["clang-tidy", "--quiet", "-p", project.build_dir, path],
                         directory, None))
            # The analyzer's report as text: no .plist files left around.
            work.append(("clang-check", path,
                         ["clang-check", "--analyze", "-p", project.build_dir,
                          "--extra-arg=-Xclang",
                          "--extra-arg=-analyzer-output=text", path],
                         None, None))
        if args.ast:
            work.append(("ast", path,
                         ["clang-check", "--ast-dump", "-p", project.build_dir,
                          "--extra-arg=-fno-color-diagnostics", path],
                         directory, os.path.join(lint, "ast", rel + ".txt")))
        if args.ir:
            work.append(("ir", path,
                         compile_args + ["-S", "-emit-llvm", "-o", "-"],
                         directory, os.path.join(lint, "ir", rel + ".ll")))
        if args.asm:
            work.append(("asm", path,
                         compile_args + ["-S", "-fno-lto", "-o", "-"],
                         directory, os.path.join(lint, "asm", rel + ".s")))
    if not args.no_check:
        for path in project.headers:
            work.append(("clangd", path,
                         ["clangd", f"--check={path}", "--check-locations=false",
                          f"--compile-commands-dir={project.build_dir}"],
                         project.source_dir, None))
    return work


def findings(kind, code, printed, project):
    """What a check found, as lines; [] when it found nothing."""
    if kind == "clangd":
        found = [m.group(1) for m in CLANGD_FINDING.finditer(printed)]
        if code != 0 and not found:
            found = [f"clangd exited with {code}"]
        return found
    if kind in ("clang-tidy", "clang-check"):
        # Only the project's own files: a header of Qt's is not ours to fix.
        found = [line for line in COMPILER_FINDING.findall(printed)
                 if os.path.abspath(line.split(":", 1)[0]).startswith(project.src)
                 or not line.startswith("/")]
        if code != 0 and not found:
            found = [f"{kind} exited with {code}"]
        return found
    # ast, ir, asm: an output, made or not.
    return [] if code == 0 else [f"{kind} failed:\n{printed.strip()}"]


def main():
    parser = argparse.ArgumentParser(
        description="lint.sh's C++ checks and outputs, per file")
    parser.add_argument("build_dir")
    parser.add_argument("source_dir")
    parser.add_argument("--no-check", action="store_true")
    parser.add_argument("--ast", action="store_true")
    parser.add_argument("--ir", action="store_true")
    parser.add_argument("--asm", action="store_true")
    parser.add_argument("--jobs", type=int, default=3)
    parser.add_argument("--only", action="append", default=[],
                        help="only the files whose path holds this text")
    args = parser.parse_args()

    project = Project(args.build_dir, args.source_dir)
    if not project.entries:
        sys.exit(f"checks: no source of {project.src} in {project.database}")
    state_path = os.path.join(project.build_dir, "lint", "state.json")
    try:
        with open(state_path) as f:
            state = json.load(f)
    except (OSError, ValueError):
        state = {}
    lock = threading.Lock()

    work = [job for job in jobs_for(project, args)
            if not args.only or any(text in job[1] for text in args.only)]
    todo = []
    results = {}
    for kind, path, command, cwd, output in work:
        name = f"{kind}:{project.rel(path)}"
        key = project.key(path, command)
        kept = state.get(name)
        if kept and kept["key"] == key and (output is None or os.path.exists(output)):
            results[name] = kept["found"]
        else:
            todo.append((name, kind, path, command, cwd, output, key))
    print(f"checks: {len(todo)} to do, {len(work) - len(todo)} unchanged",
          flush=True)

    def one(item):
        name, kind, _, command, cwd, output, key = item
        with tempfile.TemporaryDirectory() as scratch:
            code, printed = run(command, cwd or scratch, output)
        found = findings(kind, code, printed, project)
        with lock:
            state[name] = {"key": key, "found": found}
        return name, found

    with concurrent.futures.ThreadPoolExecutor(args.jobs) as pool:
        for n, (name, found) in enumerate(pool.map(one, todo), 1):
            results[name] = found
            mark = "ok" if not found else f"{len(found)} found"
            print(f"[{n}/{len(todo)}] {name}: {mark}", flush=True)

    os.makedirs(os.path.dirname(state_path), exist_ok=True)
    with open(state_path + ".part", "w") as f:
        json.dump(state, f, indent=1, sort_keys=True)
    os.replace(state_path + ".part", state_path)

    total = {}
    for name in sorted(results):
        found = results[name]
        if found:
            kind = name.split(":", 1)[0]
            total[kind] = total.get(kind, 0) + len(found)
            print(f"\n{name}:")
            for line in found:
                print(f"  {line}")
    summary = ", ".join(f"{kind} {count}" for kind, count in sorted(total.items()))
    print(f"\nchecks: {summary or 'nothing found'}")
    for kind in ("ast", "ir", "asm"):
        if getattr(args, kind):
            print(f"  {kind}: {os.path.join(project.build_dir, 'lint', kind, 'src')}")
    sys.exit(1 if total else 0)


if __name__ == "__main__":
    main()
