# /// script
# requires-python = ">=3.12"
# dependencies = ["mcp>=2.3,<3"]
# ///
"""The code documentation MCP server of OwlView (stdio): run with
`uv run --script docmcp/server.py` from the repository's root; the
project's `.mcp.json` does it.

The C++ of src/ comes from Doxygen's XML (the project's Doxyfile through
an overlay, made again when a source changes); the QML modules from their
own files, which Doxygen doesn't read."""

from __future__ import annotations

import asyncio
import sys
import threading
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

from mcp.server.mcpserver import Context, MCPServer  # noqa: E402
from mcp.server.mcpserver.exceptions import ToolError  # noqa: E402
from mcp.types import ToolAnnotations  # noqa: E402

from docmcp import doxygen, lint, model, qml  # noqa: E402
from docmcp.repo import ROOT, DocError  # noqa: E402

INSTRUCTIONS = """\
OwlView's code, as its documentation says it: the C++ of src/ (Doxygen's
XML, made again by itself when a source changed: the first call after a
change takes seconds on the phone, over a minute elsewhere) and the QML
modules MediaPlayer, MediaControls and Config (their own `//` comments).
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
_loaded: tuple[float, model.Index] | None = None


def load(force: bool = False) -> tuple[model.Index, doxygen.Stamp,
                                       str | None]:
    """The index, made again when stale; the third value says why it was
    (None: it was current)."""
    global _loaded
    stamp, reason = doxygen.ensure(force)
    with _lock:
        if _loaded is None or _loaded[0] != stamp.made:
            _loaded = (stamp.made, model.Index(doxygen.XML))
        return _loaded[1], stamp, reason


async def index(ctx: Context | None, force: bool = False) \
        -> tuple[model.Index, doxygen.Stamp, str | None]:
    """load() off the event loop, telling the client when Doxygen runs."""
    if ctx is not None and (force or doxygen.why_stale() is not None):
        await ctx.report_progress(0, 1, "running Doxygen on src/")
    try:
        found = await asyncio.to_thread(load, force)
    except DocError as error:
        raise ToolError(str(error)) from error
    if ctx is not None and found[2] is not None:
        await ctx.report_progress(1, 1, "index ready")
    return found


def refreshed(answer: dict[str, object], stamp: doxygen.Stamp,
              reason: str | None) -> dict[str, object]:
    """answer, saying so when the index was just made again."""
    if reason is not None:
        answer["index"] = f"made again ({reason}) by Doxygen " \
            f"{stamp.doxygen} in {stamp.seconds} s"
    return answer


@mcp.tool(annotations=READ)
async def doc_status(rebuild: bool = False,
                     ctx: Context | None = None) -> dict[str, object]:
    """The index: when and by which Doxygen it was made, how much it holds,
    Doxygen's warnings, and what it doesn't cover. rebuild makes it again
    even when current."""
    found, stamp, reason = await index(ctx, rebuild)
    components = qml.components()
    return refreshed({
        "made": stamp.made, "doxygen": stamp.doxygen,
        "seconds": stamp.seconds, "inputs": stamp.inputs,
        "warnings": stamp.warnings,
        "cpp": {"types": len(found.types()),
                "compounds": len(found.compounds)},
        "qml": {"modules": sorted({c.module for c in components}),
                "components": len(components)},
        "not_covered": ["Kotlin (android/src/…/*.kt)",
                        "TypeScript (src/ts/*.mts)", "tests/"],
        "where": str(doxygen.XML.relative_to(ROOT)),
    }, stamp, reason)


@mcp.tool(annotations=READ)
async def doc_search(query: str, kind: str | None = None, limit: int = 20,
                     ctx: Context | None = None) -> dict[str, object]:
    """Find classes, members and QML components by name (exact, prefix,
    substring), then by the words of their documentation. kind narrows it:
    "class", "struct", "namespace", "member", "function", "property",
    "signal", "variable", "enum", or "qml" for QML only."""
    found, stamp, reason = await index(ctx)
    hits: list[model.Hit] = []
    if kind != "qml":
        hits = found.scored(query, kind)
    if kind in QML_KINDS:
        hits += qml_hits(query, kind)
    hits.sort(key=lambda hit: (-hit[0], hit[1]))
    return refreshed({"query": query,
                      "hits": [entry for _, _, entry in hits[:limit]]},
                     stamp, reason)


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
    found, stamp, reason = await index(ctx)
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
                         stamp, reason)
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
    return refreshed(answer, stamp, reason)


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
    found, stamp, reason = await index(ctx)
    compound = found.file(path)
    if compound is None:
        raise ToolError(f"Doxygen has no file {path} (it reads src/: the "
                        "Doxyfile's INPUT)")
    types: list[dict[str, object]] = []
    for name in compound.inner:
        for inner in found.find(name):
            types.append(inner.summary())
    return refreshed({
        "file": compound.file or path, "brief": compound.brief,
        "detail": compound.detail, "classes": types,
        "members": [m.as_dict(detail=False) for m in compound.members],
    }, stamp, reason)


@mcp.tool(annotations=READ)
async def doc_hierarchy(name: str, depth: int = 2,
                        ctx: Context | None = None) -> dict[str, object]:
    """A class's bases up to the roots (QObject, QAbstractListModel…) and its derived
    classes depth levels down, from Doxygen (the class diagram in
    docs/class-diagram.md is drawn by hand and may lag)."""
    found, stamp, reason = await index(ctx)
    if not found.find(name):
        raise ToolError(f"no class {name}")
    return refreshed(found.tree(name, max(1, depth)), stamp, reason)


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
    found, stamp, reason = await index(ctx)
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
                      "total": len(findings)}, stamp, reason)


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
