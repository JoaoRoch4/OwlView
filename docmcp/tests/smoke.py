# /// script
# requires-python = ">=3.12"
# dependencies = ["mcp>=2.3,<3"]
# ///
"""Smoke test of the real server over stdio: it starts, lists its tools
and resources, and answers every tool on the real code (the first call
may run Doxygen: seconds on the phone, over a minute elsewhere).

Run from the repository's root: `uv run --script docmcp/tests/smoke.py`."""

from __future__ import annotations

import asyncio
import json
import sys
from pathlib import Path

from mcp import ClientSession
from mcp.client.stdio import StdioServerParameters, stdio_client

ROOT = Path(__file__).resolve().parents[2]
EXPECTED = {"doc_status", "doc_search", "doc_symbol", "doc_file",
            "doc_hierarchy", "doc_qml", "doc_lint"}

# Each call, and a piece its answer must hold.
CALLS: list[tuple[str, dict[str, object], str]] = [
    ("doc_status", {}, '"types"'),
    ("doc_search", {"query": "ThumbService"},
     "src/media/thumbs/thumbservice.h"),
    # No kind: the QML competes with the C++ by score, not after it.
    ("doc_search", {"query": "PlaybackSeek"}, "PlaybackSeekControl"),
    ("doc_search", {"query": "previewRequested", "kind": "signal"},
     "qml signal"),
    ("doc_lint", {}, "\"counts\""),
    ("doc_search", {"query": "PlaybackSeek", "kind": "qml"},
     "PlaybackSeekControl"),
    ("doc_symbol", {"name": "DrawText"}, '"properties"'),
    ("doc_symbol", {"name": "DrawText::font"}, "Q_PROPERTY"),
    ("doc_file", {"path": "src/presentation/style/drawtext.h"}, "BodyText"),
    ("doc_file", {"path": "MediaPlayer/BackScope.qml"}, "canGoBack"),
    ("doc_hierarchy", {"name": "BodyText"}, "AppBase"),
    ("doc_qml", {"module": "MediaControls"}, "BarButton"),
    ("doc_qml", {"component": "PlaybackSeekControl"}, "previewRequested"),
    ("doc_lint", {"paths": ["src/presentation/style/drawtext.h"]}, '"checks"'),
]


def text_of(result: object) -> str:
    """A tool result's text."""
    content = getattr(result, "content", [])
    return "".join(getattr(part, "text", "") for part in content)


async def main() -> int:
    params = StdioServerParameters(
        command="uv", args=["run", "--quiet", "--script",
                            "docmcp/server.py"], cwd=ROOT)
    async with stdio_client(params) as (read, write):
        async with ClientSession(read, write) as session:
            await session.initialize()
            tools = {tool.name for tool in (await session.list_tools()).tools}
            missing = EXPECTED - tools
            print("tools:", len(tools), "missing:", sorted(missing) or "none")
            if missing:
                return 1
            templates = await session.list_resource_templates()
            print("templates:", [t.uri_template
                                 for t in templates.resource_templates])
            page = await session.read_resource("owlview-docs://doc/design")
            print("doc design:", len(getattr(page.contents[0], "text", "")),
                  "chars")
            failed = 0
            for name, args, wanted in CALLS:
                result = await session.call_tool(name, args)
                body = text_of(result)
                good = not result.is_error and wanted in body
                failed += not good
                print("ok " if good else "BAD", name, json.dumps(args),
                      json.dumps(body)[:140])
            unknown = await session.call_tool("doc_symbol",
                                              {"name": "NoSuchClass"})
            print("unknown refused:", unknown.is_error)
            failed += not unknown.is_error
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(asyncio.run(main()))
