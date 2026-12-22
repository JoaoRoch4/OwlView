#!/usr/bin/env python3
# SPDX-License-Identifier: BSD-3-Clause
"""The unity blocks of every target, packed at configure time
(cmake/unity.cmake runs this).

  unity_blocks.py <list file> <out .cmake> <report>

<list file> has one source a line: target, kind (cpp or qml), the source CMake
compiles, and the file whose size weighs it (the .qml for qmlcachegen's C++),
tab-separated, then "budget <kind> <bytes> <members>" lines. Each target's
sources are packed in path order into blocks of at most <bytes> of source and
<members> files, so the bigger the files, the fewer share a block (the user's
request of 2026-11-20: "quanto maior o arquivo menor o bloco"); a file at or
past the budget compiles alone. A source goes into the first block that still
has room and shares no name with it: a block is one translation unit, so two
helpers of the same name in anonymous namespaces (or file-scope statics, or
macros) clash there, or worse overload each other silently. Each block is
named after its first member. Blocks once packed stay (--state): an edit, a
file that grows or a slow build moves nothing.

Writes <out .cmake> (the UNITY_GROUP of each source) and <report> (the blocks,
their size and members, and the names that kept files apart).
"""

from __future__ import annotations

import os
import re
import sys
from dataclasses import dataclass, field
from pathlib import Path

COMMENT = re.compile(r"//[^\n]*|/\*.*?\*/", re.S)
RAW_STRING = re.compile(r'R"([^(\s]*)\((?:.|\n)*?\)\1"')
STRING = re.compile(r'"(?:\\.|[^"\\\n])*"|\'(?:\\.|[^\'\\\n])*\'')
DEFINE = re.compile(r"^\s*#\s*define\s+(\w+)", re.M)
DIRECTIVE = re.compile(r"^\s*#[^\n]*(?:\\\n[^\n]*)*", re.M)
TEMPLATE = re.compile(r"^\s*template\s*<")
TYPE = re.compile(r"\b(?:struct|class|union|enum(?:\s+(?:class|struct))?)"
                  r"\s+(?:\[\[[^\]]*\]\]\s*)?(\w+)")
UNSCOPED_ENUM = re.compile(r"^\s*enum\b(?!\s+(?:class|struct)\b)")
ALIAS = re.compile(r"^\s*using\s+(\w+)\s*=")
USING_DECLARATION = re.compile(r"^\s*using\s+(?!namespace\b)[\w:]*::(\w+)\s*$")
NAMESPACE = re.compile(r"^\s*(?:inline\s+)?namespace\s*([\w:]*)\s*$")
IDENT = re.compile(r"[A-Za-z_]\w*")
KEYWORDS = {"static_assert", "operator", "return", "if", "for", "while",
            "switch", "sizeof", "decltype", "alignas", "noexcept", "const",
            "constexpr", "consteval", "constinit", "static", "inline",
            "extern", "auto", "void", "int", "bool", "char", "double", "float",
            "long", "short", "unsigned", "signed", "thread_local", "mutable",
            "volatile", "template", "typename", "struct", "class", "enum",
            "union", "using", "namespace", "explicit", "virtual", "override",
            "final", "default", "delete", "Q_DECL_UNUSED"}


def _without_angles(text: str) -> str:
    """text with every <...> (template arguments) taken out."""
    out: list[str] = []
    depth = 0
    for char in text:
        if char == "<":
            depth += 1
        elif char == ">" and depth:
            depth -= 1
        elif not depth:
            out.append(char)
    return "".join(out)


def _declared(chunk: str, braces: str) -> set[str]:
    """The names a declaration at namespace scope brings in: chunk is its text
    with what was in braces taken out, braces what was in its first braces."""
    if TEMPLATE.match(chunk):
        chunk = re.sub(r"^\s*template\s*", "", chunk)
        chunk = _without_angles(chunk)
    names: set[str] = set()
    if (match := ALIAS.match(chunk)) or (match := USING_DECLARATION.match(
            chunk)):
        return {match.group(1)}
    if chunk.lstrip().startswith(("using", "static_assert", "Q_")):
        return names
    if match := TYPE.search(chunk):
        names.add(match.group(1))
        if UNSCOPED_ENUM.match(chunk):
            names.update(m.group(0) for m in (
                IDENT.match(item.strip()) for item in braces.split(","))
                if m)
        # struct X {...} x; declares x too.
        tail = chunk[match.end():]
        if (variable := IDENT.findall(tail)) and "(" not in tail:
            names.add(variable[-1])
        return names
    head = _without_angles(chunk)
    cut = len(head)
    for stop in ("(", "=", "[", "{"):
        if (index := head.find(stop)) != -1:
            cut = min(cut, index)
    before = head[:cut].rstrip()
    if before.endswith("::") or not before:
        return names
    words = IDENT.findall(before)
    if not words or words[-1] in KEYWORDS:
        return names
    # A member's definition (Foo::bar) brings in no file-local name.
    if re.search(r"::\s*~?\s*" + re.escape(words[-1]) + r"$", before):
        return names
    names.add(words[-1])
    return names


def _continues(head: str) -> bool:
    """Whether the braces after head belong to a declaration that goes on to
    its ";" (a type, an initializer), not to a function's body."""
    if TEMPLATE.match(head):
        head = _without_angles(re.sub(r"^\s*template\s*", "", head))
    flat = _without_angles(head)
    depth = 0
    for char in flat:
        if char == "(":
            depth += 1
        elif char == ")":
            depth -= 1
        elif char == "=" and not depth:
            return True
    return TYPE.match(flat.lstrip()) is not None and "(" not in flat


def _local_names(text: str, anonymous: bool, out: set[str]) -> None:
    """Adds to out the file-local names declared in text, the body of a
    namespace: everything in an anonymous one, the statics and constants
    elsewhere. Without the named namespaces around them: ytdlp::translate
    (in ytdlp's anonymous namespace) and another file's translate are kept
    apart all the same, as a block's lookups could reach either."""
    index = 0
    chunk: list[str] = []
    braces = ""
    while index < len(text):
        char = text[index]
        if char == ";":
            _take("".join(chunk), braces, anonymous, out)
            chunk, braces = [], ""
            index += 1
            continue
        if char != "{":
            chunk.append(char)
            index += 1
            continue
        depth, end = 1, index + 1
        while end < len(text) and depth:
            depth += {"{": 1, "}": -1}.get(text[end], 0)
            end += 1
        head, body = "".join(chunk), text[index + 1:end - 1]
        index = end
        if match := NAMESPACE.match(head):
            _local_names(body, anonymous or not match.group(1), out)
            chunk, braces = [], ""
        elif re.search(r'extern\s*""\s*$', head):
            _local_names(body, anonymous, out)
            chunk, braces = [], ""
        elif _continues(head):
            chunk.append(" ")
            braces = braces or body
        else:
            _take(head, body, anonymous, out)
            chunk, braces = [], ""
    _take("".join(chunk), braces, anonymous, out)


def _take(chunk: str, braces: str, anonymous: bool, out: set[str]) -> None:
    if not chunk.strip():
        return
    local = anonymous or re.match(
        r"^\s*(?:\[\[[^\]]*\]\]\s*)?(?:static|constexpr|const|"
        r"(?:inline\s+)?(?:constexpr|const))\b", chunk) is not None
    if not local:
        return
    out.update(_declared(chunk, braces))


def strip(text: str) -> str:
    """text without comments, string literals and preprocessor lines."""
    text = RAW_STRING.sub('""', text)
    text = COMMENT.sub(" ", text)
    text = STRING.sub('""', text)
    return DIRECTIVE.sub(" ", text)


def local_names(text: str) -> set[str]:
    """The names a C++ source declares for itself alone: those of its anonymous
    namespaces, its file-scope statics and constants, and its macros (as
    #NAME). Two sources sharing one can't share a unity block."""
    names = {"#" + name for name in DEFINE.findall(COMMENT.sub(" ", text))}
    _local_names(strip(text), False, names)
    return names


@dataclass
class Source:
    path: str
    size: int
    names: set[str]


@dataclass
class Block:
    name: str
    members: list[Source] = field(default_factory=list[Source])
    # Seconds the block took to compile, as measured (or, merged, the sum of
    # its parts'); None when it hasn't compiled as it is yet.
    seconds: float | None = None

    @property
    def size(self) -> int:
        return sum(member.size for member in self.members)

    def clashes(self, other: Block) -> bool:
        return any(a.names & b.names for a in self.members
                   for b in other.members)


def _name(block: Block) -> None:
    first = Path(block.members[0].path).name
    stem = re.sub(r"(_qml)?\.(cpp|cxx|cc)$", "", first)
    block.name = re.sub(r"\W", "_", stem)


def pack(sources: list[Source], budget: int, cap: int) -> list[Block]:
    """sources, in path order, into blocks of at most budget bytes and cap
    members, never two sharing a name; one at or past budget stays alone."""
    blocks: list[Block] = []
    for source in sorted(sources, key=lambda s: s.path):
        for block in blocks:
            if (len(block.members) < cap
                    and block.size + source.size <= budget
                    and not any(source.names & m.names for m in block.members)):
                block.members.append(source)
                break
        else:
            blocks.append(Block("", [source]))
    for block in blocks:
        _name(block)
    return blocks


# The blocks stay. Until 2026-12-22 the fast ones merged by their measured
# times ("faz os blocos unity que compilam rápido se unirem", 2026-11-23),
# looked at again after every build. On a phone a block's time swings with the
# heat, so builds kept finding new blocks to merge, and the next one compiled
# them with nothing edited: a merged block is new text, which ccache misses
# too (the user, 2026-12-22: "ele sempre recompila os blocos Unity, mesmo que
# você não tenha mexido em nada"). Now only the sources decide: their sizes
# and names, and only for a source no block has yet. The times are still kept,
# for the report. A ccache hit takes a second or so and says nothing about the
# block: samples under MIN_SAMPLE are ignored.
MIN_SAMPLE = 3.0
# The state's first line. An older state (without it) has blocks of one file
# that the merging left behind: they join others once.
HEADER = ("# cmake/unity_blocks.py, blocks that stay: this build dir's unity "
          "blocks and the seconds each took to compile.")


def join_singles(blocks: list[Block], singles: list[Block], budget: int,
                 cap: int) -> list[Block]:
    """blocks with each one-file block of singles put into the smallest other
    block that has room for it and shares no name with it ("tem bloco que
    está compilando um arquivo só", the user, 2026-12-22); one no block has
    room for stays alone."""
    blocks = list(blocks)
    for single in singles:
        if len(single.members) != 1 or not any(b is single for b in blocks):
            continue
        fits = [b for b in blocks if b is not single and len(b.members) < cap
                and b.size + single.size <= budget and not b.clashes(single)]
        if not fits:
            continue
        host = min(fits, key=lambda b: (b.size, b.members[0].path))
        joined = Block("", sorted(host.members + single.members,
                                  key=lambda m: m.path))
        _name(joined)
        blocks = [b for b in blocks if b is not single and b is not host]
        blocks.append(joined)
    return blocks


@dataclass
class Kept:
    """A block of the state file: its members and its time."""
    target: str
    kind: str
    seconds: float | None
    members: list[str]


def read_state(path: Path | None) -> list[Kept]:
    """The blocks of the last plan, one a line: target, kind, seconds (- for
    none) and the members, tab-separated."""
    if path is None or not path.is_file():
        return []
    kept: list[Kept] = []
    for line in path.read_text(encoding="utf-8").splitlines():
        fields = line.split("\t")
        if len(fields) < 4 or line.startswith("#"):
            continue
        target, kind, seconds = fields[:3]
        kept.append(Kept(target, kind,
                         None if seconds == "-" else float(seconds),
                         fields[3:]))
    return kept


def write_state(path: Path, plan: dict[tuple[str, str], list[Block]]) -> None:
    lines = [HEADER]
    for (target, kind), blocks in sorted(plan.items()):
        for block in sorted(blocks, key=lambda b: b.members[0].path):
            seconds = "-" if block.seconds is None else f"{block.seconds:.1f}"
            lines.append("\t".join([target, kind, seconds,
                                    *(m.path for m in block.members)]))
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text("\n".join(lines) + "\n", encoding="utf-8")


def settled(path: Path | None) -> bool:
    """Whether the state at path was written since the blocks stay."""
    if path is None or not path.is_file():
        return False
    with open(path, encoding="utf-8") as file:
        return file.readline().rstrip("\n") == HEADER


def plan_target(sources: list[Source], kept: list[Kept], budget: int,
                cap: int, join_kept: bool) -> list[Block]:
    """One target's blocks: the kept blocks, with what is gone taken out (a
    kept block whose members now share a name goes back to packing), then
    the sources no kept block has, packed by size; one that would compile
    alone joins a block with room. With join_kept, the files of the kept
    blocks of one are packed again too."""
    present = {source.path: source for source in sources}
    blocks: list[Block] = []
    used: set[str] = set()
    for old in sorted(kept, key=lambda k: k.members[0] if k.members else ""):
        members = [present[p] for p in old.members
                   if p in present and p not in used]
        if not members or (join_kept and len(members) == 1):
            continue
        block = Block("", sorted(members, key=lambda m: m.path))
        if any(a.names & b.names for i, a in enumerate(block.members)
               for b in block.members[i + 1:]):
            continue
        if len(members) == len(old.members):
            block.seconds = old.seconds
        _name(block)
        blocks.append(block)
        used.update(m.path for m in members)
    new = pack([s for s in sources if s.path not in used], budget, cap)
    return join_singles(blocks + new, new, budget, cap)


def make_plan(targets: dict[tuple[str, str], list[Source]],
              budgets: dict[str, tuple[int, int]], kept: list[Kept],
              join_kept: bool) -> dict[tuple[str, str], list[Block]]:
    """Every target's blocks as kept, with the new sources packed."""
    return {(target, kind): plan_target(
        sources, [k for k in kept if (k.target, k.kind) == (target, kind)],
        *budgets[kind], join_kept)
        for (target, kind), sources in sorted(targets.items())}


UNITY_OBJECT = re.compile(
    r"CMakeFiles/([^/]+)\.dir/Unity/unity_(cpp|qml)_(.+)_cxx\.cxx\.o$")


def measured(build: Path, since: float) -> dict[tuple[str, str, str], float]:
    """(target, kind, block name) -> seconds of the blocks ninja compiled
    after since (the plan's date), from <build>/.ninja_log; ccache hits (under
    MIN_SAMPLE) left out."""
    log = build / ".ninja_log"
    if not log.is_file():
        return {}
    latest: dict[str, float] = {}
    for line in log.read_text(encoding="utf-8", errors="replace").splitlines():
        fields = line.split("\t")
        if len(fields) < 4 or line.startswith("#"):
            continue
        try:
            latest[fields[3]] = (int(fields[1]) - int(fields[0])) / 1000
        except ValueError:
            continue
    times: dict[tuple[str, str, str], float] = {}
    for output, seconds in latest.items():
        match = UNITY_OBJECT.search(output)
        if not match or seconds < MIN_SAMPLE:
            continue
        try:
            if (build / output).stat().st_mtime < since:
                continue
        except OSError:
            continue
        times[(match.group(1), match.group(2), match.group(3))] = seconds
    return times


def read_listing(listing: Path) -> tuple[dict[str, tuple[int, int]],
                                         dict[tuple[str, str], list[Source]]]:
    budgets: dict[str, tuple[int, int]] = {}
    targets: dict[tuple[str, str], list[Source]] = {}
    for line in listing.read_text(encoding="utf-8").splitlines():
        if line.startswith("budget "):
            _, kind, size, cap = line.split()
            budgets[kind] = (int(size), int(cap))
            continue
        target, kind, path, weight = line.split("\t")
        try:
            size = os.path.getsize(weight)
        except OSError:
            continue
        names: set[str] = set()
        if kind == "cpp":
            # qmlcachegen puts each QML file in a namespace of its own.
            names = local_names(Path(path).read_text(encoding="utf-8",
                                                     errors="replace"))
        targets.setdefault((target, kind), []).append(
            Source(path, size, names))
    return budgets, targets


def render(plan: dict[tuple[str, str], list[Block]],
           targets: dict[tuple[str, str], list[Source]],
           budgets: dict[str, tuple[int, int]]) -> tuple[str, str]:
    """The .cmake (each source's UNITY_GROUP) and the report."""
    lines = ["# Generated by cmake/unity_blocks.py; do not edit."]
    notes: list[str] = []
    for (target, kind), blocks in sorted(plan.items()):
        budget, cap = budgets[kind]
        blocks = sorted(blocks, key=lambda b: b.members[0].path)
        notes.append(f"{target} ({kind}, {budget} bytes, {cap} members): "
                     f"{len(blocks)} blocks")
        for block in blocks:
            group = f"{kind}_{block.name}"
            paths = " ".join(f'"{m.path}"' for m in block.members)
            lines.append(f"set_source_files_properties({paths}\n"
                         f"    TARGET_DIRECTORY {target}\n"
                         f"    PROPERTIES UNITY_GROUP {group})")
            seconds = ("" if block.seconds is None
                       else f", {block.seconds:.1f} s")
            notes.append(f"  {group}: {block.size} bytes{seconds}, "
                         f"{len(block.members)}: " + ", ".join(
                             Path(m.path).name for m in block.members))
        sources = targets[(target, kind)]
        clashes = sorted({
            f"{Path(a.path).name} / {Path(b.path).name}: "
            + ", ".join(sorted(a.names & b.names))
            for i, a in enumerate(sources) for b in sources[i + 1:]
            if a.names & b.names})
        notes.extend(f"  apart: {clash}" for clash in clashes)
    return "\n".join(lines) + "\n", "\n".join(notes) + "\n"


USAGE = """usage:
  unity_blocks.py <list file> <out .cmake> <report> [--state FILE]
                  [--build DIR] [--times]

Packs the unity blocks into <out .cmake> (at configure). --state keeps the
blocks, with their times, between configures and clean builds; --build is the
build dir, whose ninja log gives the times of the blocks that compiled since
<out .cmake> was written. With --times (after a build), only the times go into
the state file: no block changes."""


def keep_times(state: Path, out: Path, build: Path) -> None:
    """The state's blocks with the times of those that compiled since out
    was written; the blocks themselves as they are, read from the state, not
    from the sources, which may have changed since."""
    times = measured(build, out.stat().st_mtime)
    plan: dict[tuple[str, str], list[Block]] = {}
    for kept in read_state(state):
        block = Block("", [Source(p, 0, set()) for p in kept.members],
                      kept.seconds)
        _name(block)
        block.seconds = times.get((kept.target, kept.kind, block.name),
                                  block.seconds)
        plan.setdefault((kept.target, kept.kind), []).append(block)
    write_state(state, plan)


def run(args: list[str]) -> None:
    options: dict[str, str] = {}
    positional: list[str] = []
    times = False
    while args:
        arg = args.pop(0)
        if arg == "--times":
            times = True
        elif arg in ("--state", "--build"):
            if not args:
                sys.exit(USAGE)
            options[arg] = args.pop(0)
        else:
            positional.append(arg)
    if len(positional) != 3:
        sys.exit(USAGE)
    listing, out, report = (Path(arg) for arg in positional)
    state = Path(options["--state"]) if "--state" in options else None
    if times:
        if state is None or not state.is_file() or not out.is_file():
            sys.exit(USAGE)
        keep_times(state, out, Path(options.get("--build", ".")))
        return
    budgets, targets = read_listing(listing)
    plan = make_plan(targets, budgets, read_state(state),
                     join_kept=not settled(state))
    cmake, notes = render(plan, targets, budgets)
    out.write_text(cmake, encoding="utf-8")
    report.write_text(notes, encoding="utf-8")
    if state is not None:
        write_state(state, plan)


def main() -> None:
    if "--times" not in sys.argv:
        run(sys.argv[1:])
        return
    # After a build: a failure here must never fail the build.
    try:
        run(sys.argv[1:])
    except Exception as error:  # noqa: BLE001
        print(f"unity_blocks.py: the blocks' times weren't kept: {error}",
              file=sys.stderr)

if __name__ == "__main__":
    main()
