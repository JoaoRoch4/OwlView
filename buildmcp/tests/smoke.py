# /// script
# requires-python = ">=3.12"
# dependencies = ["mcp>=2.3,<3"]
# ///
"""Smoke test of the real server over stdio: it starts, lists its tools
and resources, and answers the read-only tools that need no network.

Run from the repository's root: `uv run --script buildmcp/tests/smoke.py`
(`--network` also calls the gh-backed read-only tools)."""

from __future__ import annotations

import asyncio
import json
import sys
from pathlib import Path

from mcp import ClientSession
from mcp.client.stdio import StdioServerParameters, stdio_client

ROOT = Path(__file__).resolve().parents[2]
EXPECTED = {"phone_status", "local_build", "local_build_status",
            "local_build_stop", "ccache_check", "build_timings", "cloud_runs",
            "cloud_run", "cloud_dispatch", "cloud_wait", "cloud_caches",
            "push_check", "diagnose", "notify"}


def text_of(result: object) -> str:
    """A tool result's text."""
    content = getattr(result, "content", [])
    return "".join(getattr(part, "text", "") for part in content)


async def main(network: bool) -> int:
    params = StdioServerParameters(
        command="uv", args=["run", "--quiet", "--script",
                            "buildmcp/server.py"], cwd=ROOT)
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
            skill = await session.read_resource(
                "owlview-build://skill/cloud-builds")
            body = getattr(skill.contents[0], "text", "")
            print("skill cloud-builds:", len(body), "chars")
            found = await session.call_tool(
                "diagnose", {"text": "##[error]No space left on device"})
            print("diagnose:", text_of(found)[:200])
            if "Free disk space" not in text_of(found):
                return 1
            refused = await session.call_tool("local_build",
                                              {"flags": "xl"})
            print("local_build xl refused:", refused.is_error,
                  text_of(refused)[:120])
            if not refused.is_error or "follow a log" not in text_of(refused):
                return 1
            calls = ["local_build_status", "phone_status"]
            if network:
                calls += ["cloud_runs", "push_check"]
            for name in calls:
                result = await session.call_tool(name, {})
                print(name, "error" if result.is_error else "ok",
                      json.dumps(text_of(result))[:160])
                if result.is_error:
                    return 1
    return 0


if __name__ == "__main__":
    sys.exit(asyncio.run(main("--network" in sys.argv)))
