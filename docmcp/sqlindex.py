"""The code index's database (codeindex/, SQLite) read as a model.Index:
the classes, members and files Doxygen's XML gives, from Clang's AST and
moc's metatypes instead."""

from __future__ import annotations

import re
import sqlite3
from contextlib import closing
from dataclasses import dataclass
from pathlib import Path

from . import model

COMPOUNDS = {"class", "struct", "union", "namespace"}
TYPES = {"class", "struct", "union"}
FUNCTIONS = {"function", "method", "constructor", "destructor"}
# What lives at namespace scope, with Doxygen's section and member kind.
FREE = {"function": ("func", "function"), "variable": ("var", "variable"),
        "enum": ("enum", "enum"), "alias": ("typedef", "typedef")}


@dataclass(frozen=True)
class Symbol:
    """One row of the symbol table (the columns docmcp reads)."""

    usr: str
    kind: str
    name: str
    qualified: str
    signature: str
    access: str
    parent_usr: str
    file: str
    line: int
    is_static: bool
    is_virtual: bool
    brief: str
    doc: str


@dataclass(frozen=True)
class QtMember:
    """One row of the qt_member table: what moc saw in a class."""

    owner: str
    kind: str  # property, signal, slot, invokable.
    name: str  # A method's with its arguments: `levelChanged(int level)`.
    type: str
    read: str
    write: str
    notify: str
    file: str
    line: int


class SqlIndex(model.Index):
    """A model.Index read from the code index's database."""

    db: Path


def connect(db: Path) -> sqlite3.Connection:
    """A reading connection to an existing database (sqlite3 would make an
    empty one); the caller closes it, which also ends the WAL it opened."""
    if not db.is_file():
        raise FileNotFoundError(db)
    conn = sqlite3.connect(db)
    conn.execute("PRAGMA query_only = ON")
    return conn


def load(db: Path) -> SqlIndex:
    """Every class, struct, union, namespace and file of the database."""
    with closing(connect(db)) as conn:
        symbols = [Symbol(str(r[0]), str(r[1]), str(r[2]), str(r[3]),
                          str(r[4]), str(r[5]), str(r[6]), str(r[7]),
                          int(r[8]), bool(r[9]), bool(r[10]), str(r[11]),
                          str(r[12]))
                   for r in conn.execute(
                       "SELECT usr, kind, name, qualified, signature, access,"
                       " parent_usr, file, line, is_static, is_virtual,"
                       " brief, doc FROM symbol ORDER BY file, line, usr")]
        bases = [(str(r[0]), str(r[1]), str(r[2])) for r in conn.execute(
            "SELECT from_usr, to_usr, to_name FROM relation"
            " WHERE kind = 'base' ORDER BY file, line")]
        qt = [QtMember(str(r[0]), str(r[1]), str(r[2]), str(r[3]), str(r[4]),
                       str(r[5]), str(r[6]), str(r[7]), int(r[8]))
              for r in conn.execute(
                  "SELECT owner, kind, name, type, read, write, notify, file,"
                  " line FROM qt_member ORDER BY file, line")]
        files = [str(r[0]) for r in conn.execute(
            "SELECT path FROM file WHERE kind != 'metatypes' ORDER BY path")]
    index = SqlIndex.of(compounds(symbols, bases, qt, files))
    index.db = db
    return index


def compounds(symbols: list[Symbol], bases: list[tuple[str, str, str]],
              qt: list[QtMember], files: list[str]) -> list[model.Compound]:
    """The compounds of the rows: one per class, struct, union and
    namespace, and one per file."""
    by_usr = {s.usr: s for s in symbols}
    in_class = {s.usr for s in symbols if s.parent_usr in by_usr
                and by_usr[s.parent_usr].kind in TYPES}
    children: dict[str, list[Symbol]] = {}
    for symbol in symbols:
        children.setdefault(symbol.parent_usr, []).append(symbol)
    out: list[model.Compound] = []
    for symbol in symbols:
        if symbol.kind not in COMPOUNDS:
            continue
        found = model.Compound(
            refid=symbol.usr, kind=symbol.kind, name=symbol.qualified,
            brief=symbol.brief, detail=detail_of(symbol.brief, symbol.doc),
            file=symbol.file, line=symbol.line,
            bases=[name for source, _, name in bases if source == symbol.usr],
            derived=[by_usr[source].qualified for source, target, _ in bases
                     if target == symbol.usr and source in by_usr],
            inner=[c.qualified for c in children.get(symbol.usr, [])
                   if c.kind in TYPES])
        if symbol.kind == "namespace":
            found.members = [free_member(c)
                             for c in children.get(symbol.usr, [])
                             if c.kind in FREE]
        else:
            owned = [m for m in qt if m.owner == symbol.qualified]
            found.members = class_members(children.get(symbol.usr, []), owned)
        out.append(found)
    for path in files:
        here = [s for s in symbols if s.file == path]
        out.append(model.Compound(
            refid=f"file:{path}", kind="file", name=Path(path).name,
            file=path,
            inner=[s.qualified for s in here if s.kind in TYPES],
            members=[free_member(s) for s in here
                     if s.kind in FREE and s.usr not in in_class]))
    return out


def class_members(symbols: list[Symbol],
                  qt: list[QtMember]) -> list[model.Member]:
    """A class's members: its properties (from moc), then its declarations
    in order, the signals and slots in moc's sections."""
    members = [property_member(p) for p in qt if p.kind == "property"]
    for symbol in symbols:
        access = symbol.access or "public"
        static = "static-" if symbol.is_static else ""
        if symbol.kind in FUNCTIONS:
            role = qt_role(symbol, qt)
            if role == "signal":
                section, kind = "signal", "signal"
            elif role == "slot":
                section, kind = f"{access}-slot", "slot"
            else:
                section, kind = f"{access}-{static}func", "function"
        elif symbol.kind in ("field", "variable"):
            # A variable in a class is a static data member.
            static = "static-" if symbol.kind == "variable" else static
            section, kind = f"{access}-{static}attrib", "variable"
        elif symbol.kind in ("enum", "alias"):
            section, kind = f"{access}-type", FREE[symbol.kind][1]
        else:
            continue  # Nested classes are compounds of their own.
        members.append(member_of(symbol, section, kind))
    return members


def qt_role(method: Symbol, qt: list[QtMember]) -> str:
    """signal, slot or "" for a method, by moc's rows of its class: by name
    and line, or by name alone when moc's line is elsewhere."""
    named = [m for m in qt if m.kind in ("signal", "slot")
             and m.name.split("(", 1)[0] == method.name]
    exact = [m for m in named if m.line == method.line]
    found = exact or named
    return found[0].kind if found else ""


def property_member(row: QtMember) -> model.Member:
    """A Q_PROPERTY as Doxygen shows one, its accessors after the type."""
    accessors = "".join(f" {word} {value}" for word, value in (
        ("READ", row.read), ("WRITE", row.write), ("NOTIFY", row.notify))
        if value)
    return model.Member(
        name=row.name, kind="property", section="property",
        protection="public", signature=f"{row.type} {row.name}{accessors}",
        brief="", detail="", file=row.file, line=row.line)


def free_member(symbol: Symbol) -> model.Member:
    """A function, variable, enum or alias of a namespace or a file."""
    section, kind = FREE[symbol.kind]
    return member_of(symbol, section, kind)


def member_of(symbol: Symbol, section: str, kind: str) -> model.Member:
    return model.Member(
        name=symbol.name, kind=kind, section=section,
        protection=symbol.access or "public", signature=symbol.signature,
        brief=symbol.brief, detail=detail_of(symbol.brief, symbol.doc),
        file=symbol.file, line=symbol.line, static=symbol.is_static,
        virtual=symbol.is_virtual)


def detail_of(brief: str, doc: str) -> str:
    """The comment after its first sentence (the brief), whatever line
    breaks the comment had between the brief's words."""
    words = brief.split()
    if not words:
        return doc.strip()
    start = re.match(r"\s*" + r"\s+".join(map(re.escape, words)), doc)
    return doc[start.end():].strip() if start else doc.strip()
