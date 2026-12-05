# /// script
# requires-python = ">=3.12"
# dependencies = ["mcp>=2.3,<3"]
# ///
"""The code documentation MCP server of OwlView (stdio): run with
`uv run --script docmcp/server.py` from the repository's root; the
project's `.mcp.json` does it.

The C++ of src/ comes from the code index's database (codeindex/, Clang's
AST in SQLite) when there is one, else from Doxygen's XML (the project's
Doxyfile through an overlay, made again when a source changes): backend.py
chooses and says why. The QML modules come from their own files, which
neither reads."""

from __future__ import annotations

import asyncio
import sqlite3
import sys
import threading
from dataclasses import dataclass
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

from mcp.server.mcpserver import Context, MCPServer  # noqa: E402
from mcp.server.mcpserver.exceptions import ToolError  # noqa: E402
from mcp.types import ToolAnnotations  # noqa: E402

from docmcp import (backend, codeindex, doxygen, lint, model,  # noqa: E402
                    qml, sqlindex)
from docmcp.repo import ROOT, DocError  # noqa: E402

INSTRUCTIONS = """\
OwlView's code, as its documentation says it: the C++ of src/ and the QML
modules MediaPlayer, MediaControls and Config (their own `//` comments).
The C++ comes from the code index (codeindex/: Clang's AST in SQLite,
brought up to date by itself when that is cheap) or, without one, from
Doxygen's XML (made again by itself when a source changed: seconds on the
phone, over a minute elsewhere); doc_status says which and why, and an
answer from an old index says so in its "index" field.
Look a class or a component up here before reading its whole header.
The rules doc_lint checks are the CLAUDE.md's: Javadoc (`/** */` above,
`/**< */` beside), the first sentence is the brief, paths and patterns
with `<…>` or `#` between backticks and never in the first sentence, and
Doxygen gives no warning. Not covered: Kotlin (android/), TypeScript
(src/ts/), the tests.
"""

mcp = MCPServer("owlview-docs", instructions=INSTRUCTIONS, version="0.1.0")

READ = ToolAnnotations(read_only_hint=True, open_world_hint=False)

_lock = threading.Lock()
_doxygen: tuple[float, model.Index] | None = None
_codeindex: tuple[float, model.Index] | None = None


@dataclass(frozen=True)
class Loaded:
    """The index an answer comes from, and how it got there."""

    index: model.Index
    backend: str  # backend.CODEINDEX or backend.DOXYGEN.
    backend_reason: str  # Why that one (backend.choose()).
    stamp: doxygen.Stamp | None  # Doxygen's, with the Doxygen backend.
    note: str | None  # What every answer says about the index, if anything.


def load_doxygen(force: bool = False) -> tuple[model.Index, doxygen.Stamp,
                                                str | None]:
    """Doxygen's index, made again when stale; the third value says why it
    was (None: it was current). doc_lint always reads this one: its
    "doxygen" check is Doxygen's warnings."""
    global _doxygen
    stamp, reason = doxygen.ensure(force)
    with _lock:
        if _doxygen is None or _doxygen[0] != stamp.made:
            _doxygen = (stamp.made, model.Index(doxygen.XML))
        return _doxygen[1], stamp, reason


def load_codeindex(force: bool = False) -> model.Index:
    """The code index's database as an index, read again when it changed
    (or force)."""
    global _codeindex
    made = codeindex.indexed_at() or 0.0
    with _lock:
        if force or _codeindex is None or _codeindex[0] != made:
            _codeindex = (made, sqlindex.load(codeindex.DB))
        return _codeindex[1]


def load(force: bool = False) -> Loaded:
    """The index backend.choose() picks; Doxygen when the database can't be
    read. force makes Doxygen's again, or reads the database again."""
    name, why = backend.choose()
    if name == backend.CODEINDEX:
        try:
            found = load_codeindex(force)
        except (OSError, sqlite3.Error) as error:
            why = f"code index unreadable ({error}): Doxygen instead"
        else:
            note = None if why == "current" else why
            return Loaded(found, name, why, None, note)
    found, stamp, reason = load_doxygen(force)
    note = None
    if reason is not None:
        note = f"made again ({reason}) by Doxygen {stamp.doxygen} in " \
            f"{stamp.seconds} s"
    return Loaded(found, backend.DOXYGEN, why, stamp, note)


async def index(ctx: Context | None, force: bool = False) -> Loaded:
    """load() off the event loop, telling the client when it may take a
    while (Doxygen or codeindex running)."""
    if ctx is not None:
        await ctx.report_progress(0, 1, "checking the index")
    try:
        found = await asyncio.to_thread(load, force)
    except DocError as error:
        raise ToolError(str(error)) from error
    if ctx is not None and found.note is not None:
        await ctx.report_progress(1, 1, "index ready")
    return found


def refreshed(answer: dict[str, object], loaded: Loaded) \
        -> dict[str, object]:
    """answer, saying so when the index was just made again, or is old."""
    if loaded.note is not None:
        answer["index"] = loaded.note
    return answer


@mcp.tool(annotations=READ)
async def doc_status(rebuild: bool = False,
                     ctx: Context | None = None) -> dict[str, object]:
    """The index: which one answers (the code index or Doxygen) and why,
    when it was made, how much it holds, Doxygen's warnings, and what it
    doesn't cover. rebuild makes Doxygen's again even when current, or
    reads the code index's database again."""
    loaded = await index(ctx, rebuild)
    found = loaded.index
    components = qml.components()
    answer: dict[str, object] = {
        "backend": loaded.backend, "backend_reason": loaded.backend_reason,
    }
    if loaded.stamp is not None:
        stamp = loaded.stamp
        answer.update({
            "made": stamp.made, "doxygen": stamp.doxygen,
            "seconds": stamp.seconds, "inputs": stamp.inputs,
            "warnings": stamp.warnings,
            "where": str(doxygen.XML.relative_to(ROOT))})
    else:
        answer.update({"made": codeindex.indexed_at(),
                       "where": str(codeindex.DB.relative_to(ROOT))})
    answer.update({
        "cpp": {"types": len(found.types()),
                "compounds": len(found.compounds)},
        "qml": {"modules": sorted({c.module for c in components}),
                "components": len(components)},
        "not_covered": ["Kotlin (android/src/…/*.kt)",
                        "TypeScript (src/ts/*.mts)", "tests/"],
    })
    return refreshed(answer, loaded)


@mcp.tool(annotations=READ)
async def doc_search(query: str, kind: str | None = None, limit: int = 20,
                     ctx: Context | None = None) -> dict[str, object]:
    """Find classes, members and QML components by name (exact, prefix,
    substring), then by the words of their documentation. kind narrows it:
    "class", "struct", "namespace", "member", "function", "property",
    "signal", "variable", "enum", or "qml" for QML only."""
    loaded = await index(ctx)
    found = loaded.index
    hits: list[model.Hit] = []
    if kind != "qml":
        hits = found.scored(query, kind)
    if kind in QML_KINDS:
        hits += qml_hits(query, kind)
    hits.sort(key=lambda hit: (-hit[0], hit[1]))
    return refreshed({"query": query,
                      "hits": [entry for _, _, entry in hits[:limit]]},
                     loaded)


# The kinds doc_search also looks for in the QML (None: everything).
QML_KINDS = {None, "qml", "member", "property", "signal", "function",
             "enum"}


def qml_hits(query: str, kind: str | None) -> list[model.Hit]:
    """The QML components and members that match query, scored as the
    C++ ones are (the comment counts as the documentation)."""
    wanted = query.strip().lower()
    words = wanted.split()
    hits: list[model.Hit] = []
    for component in qml.components():
        if kind in (None, "qml"):
            points = model.score(component.name.lower(),
                                 f"{component.module}.{component.name}"
                                 .lower(), wanted, words,
                                 component.comment.lower())
            if points:
                entry = component.summary()
                entry["kind"] = "qml component"
                hits.append((points, component.name, entry))
        for member in component.members:
            if kind not in (None, "qml", "member", member.kind):
                continue
            full = f"{component.name}.{member.name}"
            points = model.score(member.name.lower(), full.lower(), wanted,
                                 words, member.comment.lower())
            if points:
                hits.append((points - 1, full, {
                    "name": full, "kind": f"qml {member.kind}",
                    "signature": member.signature, "brief": member.comment,
                    "at": f"{component.file}:{member.line}"}))
    return hits


@mcp.tool(annotations=READ)
async def doc_symbol(name: str, members: bool = True,
                     private: bool = False,
                     ctx: Context | None = None) -> dict[str, object]:
    """A class, struct or namespace (`DrawText`, `vreduce::Render`), or one
    member (`DrawText::font`): its documentation, where it is, its bases
    and derived classes, its lines in the class diagram, and its members
    grouped (properties, signals, slots, methods, fields, types) with
    signature, brief and line. private adds the non-public members."""
    loaded = await index(ctx)
    found = loaded.index
    member_name = ""
    matches = found.find(name)
    if not matches and "::" in name:
        owner, member_name = name.rsplit("::", 1)
        matches = found.find(owner)
    if not matches:
        close = [hit["name"] for hit in found.search(name, limit=8)]
        raise ToolError(f"no class or namespace {name}"
                        + (f"; close: {', '.join(map(str, close))}"
                           if close else ""))
    if len(matches) > 1:
        raise ToolError(f"{name} names several: "
                        + ", ".join(f"{c.name} ({c.file})" for c in matches))
    compound = matches[0]
    if member_name:
        picked = [m.as_dict() for m in compound.members
                  if m.name == member_name]
        if not picked:
            raise ToolError(f"{compound.name} has no member {member_name}")
        return refreshed({"class": compound.name, "members": picked},
                         loaded)
    answer: dict[str, object] = {
        "name": compound.name, "kind": compound.kind,
        "at": f"{compound.file}:{compound.line}", "brief": compound.brief,
        "detail": compound.detail, "bases": compound.bases,
        "derived": compound.derived,
        "diagram": model.diagram_of(compound.short),
    }
    if compound.inner:
        answer["classes"] = compound.inner
    if members:
        groups: dict[str, list[dict[str, object]]] = {}
        for member in compound.members:
            if member.protection != "public" and not private:
                continue
            group = model.SECTIONS.get(member.section, member.section)
            groups.setdefault(group, []).append(member.as_dict(detail=False))
        answer["members"] = groups
    return refreshed(answer, loaded)


@mcp.tool(annotations=READ)
async def doc_file(path: str,
                   ctx: Context | None = None) -> dict[str, object]:
    """What a file declares: a header or source of src/ (its classes with
    their briefs, its free functions and variables) or a QML file of a
    module (its component)."""
    if path.endswith(".qml"):
        try:
            return qml.find(Path(path).stem).as_dict()
        except DocError as error:
            raise ToolError(str(error)) from error
    loaded = await index(ctx)
    found = loaded.index
    compound = found.file(path)
    if compound is None:
        raise ToolError(f"the {loaded.backend} index has no file {path} "
                        "(it reads src/)")
    types: list[dict[str, object]] = []
    for name in compound.inner:
        for inner in found.find(name):
            types.append(inner.summary())
    return refreshed({
        "file": compound.file or path, "brief": compound.brief,
        "detail": compound.detail, "classes": types,
        "members": [m.as_dict(detail=False) for m in compound.members],
    }, loaded)


@mcp.tool(annotations=READ)
async def doc_hierarchy(name: str, depth: int = 2,
                        ctx: Context | None = None) -> dict[str, object]:
    """A class's bases up to the roots (QObject, QAbstractListModel…) and
    its derived classes depth levels down, from the index (the class
    diagram in docs/class-diagram.md is drawn by hand and may lag)."""
    loaded = await index(ctx)
    found = loaded.index
    if not found.find(name):
        raise ToolError(f"no class {name}")
    return refreshed(found.tree(name, max(1, depth)), loaded)


@mcp.tool(annotations=READ)
def doc_qml(component: str | None = None,
            module: str | None = None) -> dict[str, object]:
    """A QML component (`PlaybackSeekControl`, `MediaControls.BarButton`):
    its base type, the comment above it, and its properties, signals,
    functions, enums and inline components with their `//` comments. With
    no component: every component (of module, if given) with the first
    sentence of its comment. The C++ types QML uses (io.qt.filenameprovider)
    are in doc_symbol."""
    try:
        if component:
            return qml.find(component).as_dict()
        found = [c.summary() for c in qml.components()
                 if not module or c.module == module]
    except DocError as error:
        raise ToolError(str(error)) from error
    if module and not found:
        raise ToolError(f"no QML module {module} (there are: "
                        f"{', '.join(sorted(qml.modules()))})")
    return {"components": found}


@mcp.tool(annotations=READ)
async def doc_lint(paths: list[str] | None = None,
                   checks: list[str] | None = None, limit: int = 60,
                   ctx: Context | None = None) -> dict[str, object]:
    """The CLAUDE.md's documentation rules over src/ (or paths, files or
    folders): "doxygen" (its warnings), "html" (`<…>` or `#name` outside
    backticks, which Doxygen drops or links), "first-sentence" (a path or
    pattern in the brief), "line-comment" (`//` above a declaration in a
    header). "undocumented" (public declarations with no documentation:
    coverage, not a rule) runs only when asked."""
    asked = checks or [c for c in lint.CHECKS if c != "undocumented"]
    unknown = [c for c in asked if c not in lint.CHECKS]
    if unknown:
        raise ToolError(f"unknown checks {unknown}; there are "
                        f"{list(lint.CHECKS)}")
    # Doxygen's index always: the "doxygen" check is its warnings.
    if ctx is not None and doxygen.why_stale() is not None:
        await ctx.report_progress(0, 1, "running Doxygen on src/")
    try:
        found, stamp, reason = await asyncio.to_thread(load_doxygen)
    except DocError as error:
        raise ToolError(str(error)) from error
    note = None if reason is None else f"made again ({reason}) by " \
        f"Doxygen {stamp.doxygen} in {stamp.seconds} s"
    try:
        findings = await asyncio.to_thread(
            lint.run, found, doxygen.warnings(), paths, asked)
    except DocError as error:
        raise ToolError(str(error)) from error
    counts: dict[str, int] = {}
    for finding in findings:
        counts[finding.check] = counts.get(finding.check, 0) + 1
    return refreshed({"checks": asked, "counts": counts,
                      "findings": [f.as_dict() for f in findings[:limit]],
                      "shown": min(limit, len(findings)),
                      "total": len(findings)},
                     Loaded(found, backend.DOXYGEN, "doc_lint reads Doxygen",
                            stamp, note))


@mcp.resource("owlview-docs://doc/{name}", mime_type="text/markdown")
def doc(name: str) -> str:
    """A page of docs/ (`design`, `class-diagram`, `AGENTS-QUICKSTART`,
    `file-index`…), read from the repository."""
    path = (ROOT / "docs" / f"{name.removesuffix('.md')}.md").resolve()
    if path.parent != (ROOT / "docs").resolve() or not path.exists():
        pages = sorted(p.stem for p in (ROOT / "docs").glob("*.md"))
        raise DocError(f"no page docs/{name}.md (there are: "
                        f"{', '.join(pages)})")
    return path.read_text("utf-8")


if __name__ == "__main__":
    mcp.run("stdio")
