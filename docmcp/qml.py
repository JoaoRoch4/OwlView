"""The QML modules' components, read by hand: Doxygen's INPUT is src/ only,
and the QML's comments are plain `//` lines above what they describe (no
doxyqml yet; TODO.md). The QML is strictly typed (no `var`, annotated
functions), so each declaration names its types and a line parser is
enough.

Which files make a module comes from its CMakeLists.txt (QML_FILES); the
qmldir files in the source tree are stale and unused."""

from __future__ import annotations

import re
from dataclasses import dataclass, field
from pathlib import Path

from .repo import ROOT, DocError, tracked

MODULE = re.compile(r"qt_add_qml_module\s*\(\s*(\w+)(.*?)\n\)", re.S)
URI = re.compile(r'URI\s+"?([\w.]+)"?')
KEYWORD = re.compile(r"^[A-Z][A-Z_]+$")

PROPERTY = re.compile(
    r"^(?P<mods>(?:(?:readonly|required|default|final|virtual|override)"
    r"\s+)*)property\s+(?P<type>[\w.]+(?:<[\w.]+>)?)\s+(?P<name>\w+)"
    r"\s*(?::\s*(?P<value>.*))?$")
REQUIRED = re.compile(r"^required\s+(?P<name>\w+)\s*$")
SIGNAL = re.compile(r"^signal\s+(?P<name>\w+)\s*(?:\((?P<args>.*)\))?")
FUNCTION = re.compile(
    r"^function\s+(?P<name>\w+)\s*\((?P<args>[^)]*)\)"
    r"\s*(?::\s*(?P<ret>[\w.<>]+))?")
ENUM = re.compile(r"^enum\s+(?P<name>\w+)")
INLINE = re.compile(r"^component\s+(?P<name>\w+)\s*:\s*(?P<base>[\w.]+)")
OBJECT = re.compile(r"^(?P<type>[A-Z][\w.]*)\s*\{")
ID = re.compile(r"^id\s*:\s*(?P<id>\w+)")


@dataclass(frozen=True)
class QmlMember:
    """A property, signal, function, enum or inline component."""

    kind: str
    name: str
    signature: str
    comment: str
    line: int

    def as_dict(self) -> dict[str, object]:
        """The member for a tool's answer."""
        return {"kind": self.kind, "name": self.name,
                "signature": self.signature, "comment": self.comment,
                "line": self.line}


@dataclass
class Component:
    """One .qml file of a module."""

    name: str
    module: str
    file: str
    base: str = ""
    comment: str = ""
    singleton: bool = False
    pragmas: list[str] = field(default_factory=lambda: [])
    members: list[QmlMember] = field(default_factory=lambda: [])

    def summary(self) -> dict[str, object]:
        """One line of a listing: the name and the comment's first
        sentence."""
        first = re.split(r"(?<=[.!?])\s", self.comment, maxsplit=1)[0]
        return {"name": self.name, "module": self.module, "base": self.base,
                "about": first, "file": self.file}

    def as_dict(self) -> dict[str, object]:
        """The whole component."""
        return {"name": self.name, "module": self.module, "base": self.base,
                "file": self.file, "singleton": self.singleton,
                "pragmas": self.pragmas, "comment": self.comment,
                "members": [member.as_dict() for member in self.members]}


def _scan(line: str) -> tuple[str, int]:
    """line's code without its strings' contents, and where its trailing
    `//` comment starts (len(line) when it has none)."""
    out = ""
    quote = ""
    i = 0
    while i < len(line):
        char = line[i]
        if quote:
            if char == "\\":
                i += 2
                continue
            if char == quote:
                quote = ""
                out += char
        elif char in "\"'`":
            quote = char
            out += char
        elif line.startswith("//", i):
            return out.rstrip(), i
        else:
            out += char
        i += 1
    return out.rstrip(), len(line)


def code_of(line: str) -> str:
    """line without its strings' contents and its trailing comment, for
    counting braces."""
    return _scan(line)[0]


def without_comment(line: str) -> str:
    """line without its trailing `//` comment (a `//` in a string stays)."""
    return line[:_scan(line)[1]].rstrip()


def modules(root: Path = ROOT) -> dict[str, tuple[Path, list[str]]]:
    """Each QML module's URI, its folder and its QML_FILES, from the
    CMakeLists.txt files git tracks (tests and ports aside)."""
    found: dict[str, tuple[Path, list[str]]] = {}
    for name in tracked("CMakeLists.txt", "*/CMakeLists.txt"):
        if name.startswith(("tests/", "ports/")):
            continue
        path = root / name
        for match in MODULE.finditer(path.read_text("utf-8")):
            body = match.group(2)
            uri = URI.search(body)
            files: list[str] = []
            listing = False
            for word in re.findall(r'"[^"]*"|\S+', body):
                bare = word.strip('"')
                if KEYWORD.match(bare):
                    listing = bare == "QML_FILES"
                elif listing and bare.endswith(".qml"):
                    files.append(bare)
            if files:
                found[uri.group(1) if uri else match.group(1)] = \
                    (path.parent, files)
    return found


def parse(path: Path, module: str, singleton: bool = False) -> Component:
    """One .qml file: its root type, the comment above it, and the root
    object's (depth 1) declarations with the `//` comments above each."""
    lines = path.read_text("utf-8").splitlines()
    try:
        shown = str(path.relative_to(ROOT))
    except ValueError:
        shown = str(path)
    component = Component(path.stem, module, shown, singleton=singleton)
    depth = 0
    pending: list[str] = []
    in_block_comment = False
    for number, raw in enumerate(lines, 1):
        line = raw.strip()
        if in_block_comment:
            in_block_comment = "*/" not in line
            continue
        if line.startswith("/*"):
            in_block_comment = "*/" not in line
            continue
        if line.startswith("//"):
            text = line[2:].strip()
            if not text.startswith(("SPDX-", "Copyright", "qmllint")):
                pending.append(text)
            continue
        if not line:
            if depth == 0:
                pending = []  # A comment cut off by a blank line is loose.
            continue
        if depth == 0:
            if line.startswith("pragma "):
                component.pragmas.append(line[len("pragma "):])
                if line == "pragma Singleton":
                    component.singleton = True
            elif not component.base and (found := OBJECT.match(line)):
                component.base = found.group("type")
                component.comment = " ".join(pending)
        elif depth == 1:
            member = _member(without_comment(line), " ".join(pending),
                             number)
            if member is not None:
                component.members.append(member)
        if not line.startswith(("import ", "pragma ")):
            pending = []
        code = code_of(line)
        depth += code.count("{") - code.count("}")
    return component


def _member(line: str, comment: str, number: int) -> QmlMember | None:
    if found := PROPERTY.match(line):
        mods = found.group("mods").split()
        value = (found.group("value") or "").strip().rstrip("{").strip()
        signature = " ".join([*mods, "property", found.group("type"),
                              found.group("name")])
        if value and found.group("type") != "alias":
            signature += f": {value[:80]}"
        elif value:
            signature += f": {value}"
        return QmlMember("property", found.group("name"), signature,
                         comment, number)
    if found := REQUIRED.match(line):
        return QmlMember("property", found.group("name"), line, comment,
                         number)
    if found := SIGNAL.match(line):
        return QmlMember("signal", found.group("name"),
                         f"signal {found.group('name')}"
                         f"({found.group('args') or ''})", comment, number)
    if found := FUNCTION.match(line):
        ret = found.group("ret")
        return QmlMember("function", found.group("name"),
                         f"function {found.group('name')}"
                         f"({found.group('args')})"
                         + (f" : {ret}" if ret else ""), comment, number)
    if found := ENUM.match(line):
        return QmlMember("enum", found.group("name"), line.rstrip("{ "),
                         comment, number)
    if found := INLINE.match(line):
        return QmlMember("component", found.group("name"),
                         f"component {found.group('name')}: "
                         f"{found.group('base')}", comment, number)
    return None


def singletons(folder: Path) -> set[str]:
    """The files a module's CMakeLists.txt marks QT_QML_SINGLETON_TYPE."""
    text = (folder / "CMakeLists.txt").read_text("utf-8")
    out: set[str] = set()
    for match in re.finditer(r"set_source_files_properties\s*\((.*?)\)",
                             text, re.S):
        if "QT_QML_SINGLETON_TYPE" in match.group(1):
            out.update(re.findall(r"([\w/]+\.qml)", match.group(1)))
    return out


def components(root: Path = ROOT) -> list[Component]:
    """Every component of every QML module."""
    out: list[Component] = []
    for module, (folder, files) in sorted(modules(root).items()):
        marked = singletons(folder)
        for name in files:
            path = folder / name
            if path.exists():
                out.append(parse(path, module, name in marked))
    return out


def find(name: str, root: Path = ROOT) -> Component:
    """One component by name (`PlaybackSeekControl`, with or without
    `.qml`, or `Module.Name`)."""
    wanted = name.removesuffix(".qml")
    module = ""
    if "." in wanted and wanted.rsplit(".", 1)[0] in modules(root):
        module, wanted = wanted.rsplit(".", 1)
    found = [c for c in components(root) if c.name == wanted
             and (not module or c.module == module)]
    if not found:
        close = [c.name for c in components(root)
                 if wanted.lower() in c.name.lower()][:10]
        raise DocError(f"no QML component {name}"
                       + (f"; close: {', '.join(close)}" if close else ""))
    if len(found) > 1:
        raise DocError(f"{name} is in several modules: "
                       + ", ".join(c.module for c in found))
    return found[0]
