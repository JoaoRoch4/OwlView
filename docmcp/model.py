"""Doxygen's XML read into classes, members and files, and searched.

Tolerant on purpose: Termux's Doxygen (1.18) and Fedora's (1.16) write
slightly different XML, and a missing element reads as empty."""

from __future__ import annotations

import re
import xml.etree.ElementTree as ET
from dataclasses import dataclass, field
from pathlib import Path
from typing import Self

from .repo import ROOT

KINDS = {"class", "struct", "union", "namespace", "file", "interface"}
TYPES = {"class", "struct", "union", "interface"}

Hit = tuple[int, str, dict[str, object]]  # Score, name, the answer.

# How a member's section reads (Doxygen's sectiondef kinds, shortened).
SECTIONS = {
    "property": "properties", "signal": "signals",
    "public-slot": "slots", "protected-slot": "slots",
    "private-slot": "slots", "public-type": "types",
    "public-func": "methods", "public-static-func": "methods",
    "public-attrib": "fields", "public-static-attrib": "fields",
    "func": "functions", "var": "variables", "typedef": "types",
    "enum": "types", "define": "macros",
}


@dataclass(frozen=True)
class Member:
    """A member of a class, or a free function or variable of a file or
    namespace."""

    name: str
    kind: str  # function, property, signal, variable, enum, typedef...
    section: str  # Doxygen's sectiondef kind (public-func, property...).
    protection: str
    signature: str
    brief: str
    detail: str
    file: str
    line: int
    static: bool = False
    virtual: bool = False

    @property
    def documented(self) -> bool:
        """True when it has a brief or a detailed description."""
        return bool(self.brief or self.detail)

    def as_dict(self, detail: bool = True) -> dict[str, object]:
        """The member for a tool's answer."""
        out: dict[str, object] = {"name": self.name, "kind": self.kind,
                                  "signature": self.signature,
                                  "brief": self.brief,
                                  "at": f"{self.file}:{self.line}"}
        if detail and self.detail:
            out["detail"] = self.detail
        if self.protection != "public":
            out["protection"] = self.protection
        return out


@dataclass
class Compound:
    """A class, struct, namespace or file."""

    refid: str
    kind: str
    name: str
    brief: str = ""
    detail: str = ""
    file: str = ""
    line: int = 0
    bases: list[str] = field(default_factory=lambda: [])
    derived: list[str] = field(default_factory=lambda: [])
    members: list[Member] = field(default_factory=lambda: [])
    inner: list[str] = field(default_factory=lambda: [])  # Its classes.

    @property
    def short(self) -> str:
        """The name without namespaces."""
        return self.name.rsplit("::", 1)[-1]

    @property
    def anonymous(self) -> bool:
        """True for what lives in an anonymous namespace (Doxygen names it
        `anonymous_namespace{<file>}`, Clang `(anonymous namespace)`)."""
        return ("anonymous_namespace{" in self.name
                or "(anonymous namespace)" in self.name)

    def summary(self) -> dict[str, object]:
        """One line of a listing."""
        return {"name": self.name, "kind": self.kind, "brief": self.brief,
                "at": f"{self.file}:{self.line}" if self.line else self.file}


def text(node: ET.Element | None) -> str:
    """A description as plain text: paragraphs apart, code in backticks,
    lists as dashes, parameters and returns named."""
    if node is None:
        return ""
    return re.sub(r"\n{3,}", "\n\n", _render(node)).strip()


def _render(node: ET.Element, code: bool = False) -> str:
    tag = node.tag
    code = code or tag in ("programlisting", "codeline", "verbatim")

    def prose(value: str | None) -> str:
        # The comment's own line breaks are not the text's: only the
        # structure (paragraphs, lists) breaks lines.
        return (value or "") if code else re.sub(r"\s+", " ", value or "")

    inner = prose(node.text) + "".join(
        _render(child, code) + prose(child.tail) for child in node)
    if tag == "computeroutput":
        return f"`{inner}`"
    if tag == "para":
        return f"\n\n{inner.strip()}\n\n"
    if tag == "listitem":
        return f"\n- {inner.strip()}"
    if tag in ("itemizedlist", "orderedlist"):
        return f"\n{inner}\n"
    if tag == "parameterlist":
        label = {"param": "Parameters", "retval": "Returns",
                 "exception": "Throws"}.get(node.get("kind", ""), "")
        return f"\n\n{label}:{inner}\n\n" if label else inner
    if tag == "parameteritem":
        return f"\n- {inner.strip()}"
    if tag == "parameternamelist":
        return f"{inner.strip()}: "
    if tag == "simplesect":
        label = node.get("kind", "").capitalize()
        return f"\n\n{label}: {inner.strip()}\n\n"
    if tag == "programlisting":
        return f"\n\n```\n{inner}\n```\n\n"
    if tag == "codeline":
        return inner + "\n"
    if tag == "sp":
        return " "
    if tag == "linebreak":
        return "\n"
    return inner


def _flat(node: ET.Element | None) -> str:
    """An element's text in one line (types, definitions)."""
    if node is None:
        return ""
    return " ".join("".join(node.itertext()).split())


def _location(node: ET.Element) -> tuple[str, int]:
    where = node.find("location")
    if where is None:
        return "", 0
    path = where.get("file", "")
    prefix = f"{ROOT}/"
    if path.startswith(prefix):
        path = path[len(prefix):]
    try:
        line = int(where.get("line", "0"))
    except ValueError:
        line = 0
    return path, line


def parse_member(node: ET.Element, section: str) -> Member:
    """One memberdef."""
    path, line = _location(node)
    kind = node.get("kind", "")
    definition = _flat(node.find("definition"))
    args = _flat(node.find("argsstring"))
    if kind == "property":
        signature = f"Q_PROPERTY {_flat(node.find('type'))} " \
            f"{_flat(node.find('name'))}"
    elif kind == "enum":
        values = [_flat(value.find("name"))
                  for value in node.findall("enumvalue")]
        signature = f"enum {_flat(node.find('name'))} {{ " \
            f"{', '.join(values)} }}"
    else:
        signature = f"{definition}{args}".strip()
    return Member(
        name=_flat(node.find("name")), kind=kind, section=section,
        protection=node.get("prot", "public"), signature=signature,
        brief=text(node.find("briefdescription")),
        detail="\n\n".join(part for part in (
            text(node.find("detaileddescription")),
            text(node.find("inbodydescription"))) if part),
        file=path, line=line, static=node.get("static") == "yes",
        virtual=node.get("virt", "non-virtual") != "non-virtual")


def parse_compound(path: Path) -> Compound | None:
    """One compound file (classX.xml, fileY.xml...); None for the kinds the
    index doesn't keep (pages, folders)."""
    root = ET.parse(path).getroot().find("compounddef")
    if root is None or root.get("kind") not in KINDS:
        return None
    file, line = _location(root)
    found = Compound(
        refid=root.get("id", path.stem), kind=root.get("kind", ""),
        name=_flat(root.find("compoundname")),
        brief=text(root.find("briefdescription")),
        detail=text(root.find("detaileddescription")), file=file,
        line=line,
        bases=[_flat(base) for base in root.findall("basecompoundref")],
        derived=[_flat(child)
                 for child in root.findall("derivedcompoundref")],
        inner=[_flat(inner) for inner in root.findall("innerclass")])
    for section in root.findall("sectiondef"):
        kind = section.get("kind", "")
        for member in section.findall("memberdef"):
            found.members.append(parse_member(member, kind))
    return found


class Index:
    """Every compound of one Doxygen XML folder, or of another source
    (the code index's database: sqlindex) through of()."""

    compounds: list[Compound]
    by_name: dict[str, Compound]

    def __init__(self, folder: Path) -> None:
        compounds: list[Compound] = []
        for path in sorted(folder.glob("*.xml")):
            if path.name in ("index.xml", "Doxyfile.xml"):
                continue
            try:
                found = parse_compound(path)
            except ET.ParseError:
                continue
            if found is not None:
                compounds.append(found)
        self._keep(compounds)

    @classmethod
    def of(cls, compounds: list[Compound]) -> Self:
        """An index of compounds read elsewhere."""
        index = cls.__new__(cls)
        index._keep(compounds)
        return index

    def _keep(self, compounds: list[Compound]) -> None:
        self.compounds = compounds
        self.by_name = {c.name: c for c in compounds if c.kind != "file"}

    def types(self) -> list[Compound]:
        """The classes and structs, anonymous namespaces' last."""
        return sorted((c for c in self.compounds if c.kind in TYPES),
                      key=lambda c: (c.anonymous, c.name))

    def find(self, name: str) -> list[Compound]:
        """The compounds called name: by full name, then by the short one
        (`DrawText` finds `DrawText`, `Render` finds `vreduce::Render`)."""
        if name in self.by_name:
            return [self.by_name[name]]
        return [c for c in self.compounds
                if c.kind != "file" and c.short == name]

    def file(self, path: str) -> Compound | None:
        """A file compound by its path from the root (or its name, when
        only one file has it)."""
        files = [c for c in self.compounds if c.kind == "file"]
        exact = [c for c in files if c.file == path]
        if exact:
            return exact[0]
        named = [c for c in files if c.name == Path(path).name]
        return named[0] if len(named) == 1 else None

    def search(self, query: str, kind: str | None = None,
               limit: int = 20) -> list[dict[str, object]]:
        """Names first (exact, then prefix, then substring), then briefs
        and details that hold every word of the query."""
        return [entry for _, _, entry in self.scored(query, kind)][:limit]

    def scored(self, query: str, kind: str | None = None) -> list[Hit]:
        """Every hit of search() with its score and name, best first (to
        merge with other hits, such as the QML's)."""
        wanted = query.strip().lower()
        words = wanted.split()
        hits: list[Hit] = []
        for compound in self.compounds:
            if compound.kind == "file":
                continue
            if kind in (None, "class", compound.kind):
                points = score(compound.short.lower(), compound.name.lower(),
                               wanted, words,
                               f"{compound.brief} {compound.detail}".lower())
                if points:
                    entry = compound.summary()
                    hits.append((points - compound.anonymous * 5,
                                 compound.name, entry))
            bases = {base.rsplit("::", 1)[-1] for base in compound.bases}
            for member in compound.members:
                if kind not in (None, "member", member.kind):
                    continue
                if member.name in bases:  # `using Base::Base`.
                    continue
                full = f"{compound.name}::{member.name}"
                points = score(member.name.lower(), full.lower(), wanted,
                               words,
                               f"{member.brief} {member.detail}".lower())
                if points:
                    entry = member.as_dict(detail=False)
                    entry["name"] = full
                    hits.append((points - 1 - compound.anonymous * 5, full,
                                 entry))
        hits.sort(key=lambda hit: (-hit[0], hit[1]))
        seen: set[str] = set()
        out: list[Hit] = []
        for hit in hits:
            # One entry per declaration (a getter and its property are two).
            key = f"{hit[2].get('signature', hit[1])}@{hit[2].get('at')}"
            if key not in seen:
                seen.add(key)
                out.append(hit)
        return out

    def tree(self, name: str, depth: int) -> dict[str, object]:
        """name's bases up to the roots and its derived classes depth
        levels down."""
        def up(type_name: str, seen: set[str]) -> list[dict[str, object]]:
            found = self.find(type_name)
            if not found or type_name in seen:
                return []
            seen.add(type_name)
            return [{"name": base, "bases": up(base, seen)}
                    for base in found[0].bases]

        def down(type_name: str, level: int) -> list[dict[str, object]]:
            found = self.find(type_name)
            if not found:
                return []
            out: list[dict[str, object]] = []
            for child in found[0].derived:
                entry: dict[str, object] = {"name": child}
                if level < depth:
                    below = down(child, level + 1)
                    if below:
                        entry["derived"] = below
                elif any(c.derived for c in self.find(child)):
                    entry["more"] = "deeper than depth"
                out.append(entry)
            return out

        return {"name": name, "bases": up(name, set()),
                "derived": down(name, 1)}


def score(short: str, full: str, wanted: str, words: list[str],
           prose: str) -> int:
    if wanted in (short, full):
        return 100
    if short.startswith(wanted):
        return 60
    if wanted in full:
        return 40
    if words and all(word in prose for word in words):
        return 10
    return 0


_diagram_cache: dict[float, list[tuple[str, str]]] = {}


def diagram_lines(path: Path = ROOT / "docs" / "class-diagram.md") \
        -> list[tuple[str, str]]:
    """The class diagram's relation lines, each with its ## section: the
    hand-drawn map (it may lag the code; the XML is the truth)."""
    if not path.exists():
        return []
    stamp = path.stat().st_mtime
    if stamp not in _diagram_cache:
        section = ""
        lines: list[tuple[str, str]] = []
        in_block = False
        for line in path.read_text("utf-8").splitlines():
            if line.startswith("## "):
                section = line[3:].strip()
            elif line.strip().startswith("```"):
                in_block = not in_block
            elif in_block and re.search(r"(<\|--|--\|>|\*--|o--|-->|\.\.>|"
                                        r"--o|--\*|\.\.\|>|--)", line):
                lines.append((section, line.strip()))
        _diagram_cache.clear()
        _diagram_cache[stamp] = lines
    return _diagram_cache[stamp]


def diagram_of(name: str, path: Path = ROOT / "docs" / "class-diagram.md") \
        -> list[str]:
    """The diagram's lines that name the class, as `section: line`."""
    word = re.compile(rf"(?<![\w]){re.escape(name)}(?![\w])")
    return [f"{section}: {line}" for section, line in diagram_lines(path)
            if word.search(line)]
