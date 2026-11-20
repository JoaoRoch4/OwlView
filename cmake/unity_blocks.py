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
named after its first member, so a file that grows reshuffles only its
neighbours' blocks.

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

    @property
    def size(self) -> int:
        return sum(member.size for member in self.members)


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
        first = Path(block.members[0].path).name
        stem = re.sub(r"(_qml)?\.(cpp|cxx|cc)$", "", first)
        block.name = re.sub(r"\W", "_", stem)
    return blocks


def main() -> None:
    if len(sys.argv) != 4:
        sys.exit(__doc__)
    listing, out, report = (Path(arg) for arg in sys.argv[1:])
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
    lines = ["# Generated by cmake/unity_blocks.py; do not edit."]
    notes: list[str] = []
    for (target, kind), sources in sorted(targets.items()):
        budget, cap = budgets[kind]
        blocks = pack(sources, budget, cap)
        notes.append(f"{target} ({kind}, {budget} bytes, {cap} members): "
                     f"{len(blocks)} blocks")
        for block in blocks:
            group = f"{kind}_{block.name}"
            paths = " ".join(f'"{m.path}"' for m in block.members)
            lines.append(f"set_source_files_properties({paths}\n"
                         f"    TARGET_DIRECTORY {target}\n"
                         f"    PROPERTIES UNITY_GROUP {group})")
            notes.append(f"  {group}: {block.size} bytes, "
                         f"{len(block.members)}: " + ", ".join(
                             Path(m.path).name for m in block.members))
        clashes = sorted({
            f"{Path(a.path).name} / {Path(b.path).name}: "
            + ", ".join(sorted(a.names & b.names))
            for i, a in enumerate(sources) for b in sources[i + 1:]
            if a.names & b.names})
        notes.extend(f"  apart: {clash}" for clash in clashes)
    out.write_text("\n".join(lines) + "\n", encoding="utf-8")
    report.write_text("\n".join(notes) + "\n", encoding="utf-8")


if __name__ == "__main__":
    main()
