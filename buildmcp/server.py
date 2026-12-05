# /// script
# requires-python = ">=3.15"
# dependencies = ["mcp>=2.3,<3", "pyyaml>=6"]
# ///
"""The build MCP server of OwlView (stdio): run with
`uv run --script buildmcp/server.py` from the repository's root; the
project's `.mcp.json` does it.

Every tool drives what the project already has (./buildApk.py, gh, adb,
native) and reads its rules from the build skills, the workflow files and
buildApk's own parser at run time."""

from __future__ import annotations

import sys
from pathlib import Path
from typing import Any

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

from mcp.server.mcpserver import Context, MCPServer  # noqa: E402
from mcp.server.mcpserver.exceptions import ToolError  # noqa: E402
from mcp.types import ToolAnnotations  # noqa: E402

from buildmcp import (ccache, cloud, knowledge, localbuild,  # noqa: E402
                      phone)
from buildmcp.repo import BuildError  # noqa: E402

INSTRUCTIONS = """\
OwlView's builds: the phone (Termux, through ./buildApk.py), the PC, and
GitHub Actions. The rules these tools enforce or remind you of:
- Tests run in the cloud, never on the phone (slow, it heats up).
- One heavy local job at a time; nothing heavy when the phone is hot
  (phone_status); -M (closing the user's apps) only after asking the user.
- Before pushing to main: push_check. If a Build APK someone waits for is
  running, commit and push after it ends: a push cancels its group.
- Wait for runs with cloud_wait; for long waits run its background_command
  with Bash run_in_background (polls the status, never `gh run watch`).
- A red run is never installed (./buildApk.py -g refuses it).
- Never delete caches, uninstall the app, or sign a release with the debug
  key: those are the user's calls.
- The skills cloud-builds, cloud-tests, build-optimization and pc-build
  hold the details: resources owlview-build://skill/<name>.
"""

mcp = MCPServer("owlview-build", instructions=INSTRUCTIONS, version="0.1.0")

READ = ToolAnnotations(read_only_hint=True, open_world_hint=True)
LOCAL_READ = ToolAnnotations(read_only_hint=True, open_world_hint=False)
SPEND = ToolAnnotations(read_only_hint=False, destructive_hint=False,
                        idempotent_hint=False, open_world_hint=True)


def guarded(error: BuildError | KeyError) -> str:
    """An error's message, for the tool's error result."""
    return str(error).strip("'\"")


@mcp.tool(annotations=LOCAL_READ)
def phone_status() -> dict[str, object]:
    """The phone now: adb device, Android thermal status (0 none … 6
    shutdown; 2+ is hot), skin and battery temperature, free memory, and
    whether a heavy build may start. On the PC: adb's view only."""
    return phone.state().as_dict() | {"local_runs": localbuild.live_runs()}


@mcp.tool(annotations=SPEND)
def local_build(flags: str, port: int | None = None,
                confirm_free_memory: bool = False,
                ignore_heat: bool = False) -> dict[str, object]:
    """Start ./buildApk.py in the background and return its log.

    flags: buildApk's letters without the dash, e.g. "" (the APK), "x"
    (ThinLTO -O3), "xC" (checked first), "D" (debuggable), "A" (all three),
    "g" (the cloud's APK: download, sign, install), "Ag", "tg", "xn"
    (no install), "xk" (checks only). Its own parser validates them; -l,
    -T, -p, -B, -K are refused here. port: the wireless-debugging port
    (-P). Refuses while another run is alive, when the phone is hot or low
    on memory (unless ignore_heat, only on the user's word), and -M unless
    confirm_free_memory after asking the user. Saves a ccache baseline so
    ccache_check shows this build's own hits afterwards."""
    try:
        return localbuild.start(flags, port, confirm_free_memory,
                                ignore_heat)
    except BuildError as error:
        raise ToolError(guarded(error)) from error


@mcp.tool(annotations=LOCAL_READ)
def local_build_status(lines: int = 40) -> dict[str, object]:
    """The newest ./buildApk.py run: whether its worker is alive, and the
    last lines of its log (logs/buildApk-<preset>-<date>.log)."""
    return localbuild.status(lines)


@mcp.tool(annotations=ToolAnnotations(read_only_hint=False,
                                      destructive_hint=True,
                                      open_world_hint=False))
def local_build_stop() -> str:
    """Stop the newest running ./buildApk.py (-K): its process group gets
    SIGTERM and the boost is undone."""
    return localbuild.stop()


@mcp.tool(annotations=LOCAL_READ)
def ccache_check(where: str = "local", run_id: int | None = None,
                 build_dir: str | None = None,
                 rebaseline: bool = False) -> dict[str, object]:
    """Check and diagnose ccache.

    where="local": the build machine's ccache (Termux's on the phone, the
    PC's own): hit rate, direct vs preprocessed hits, cache fill, every
    refusal counter (e.g. could_not_use_precompiled_header) with its cause
    and fix, and ccache.conf's settings. Counts since the baseline that
    local_build saves before each build (else the lifetime totals);
    rebaseline=true starts a new window now.
    where="cloud": a GitHub run's ccache summary per job (run_id, or the
    newest finished Build APK), with the ccache cache it restored and saved
    and its CCACHE_* settings.
    build_dir (e.g. "build-max"): also the last build's objects from its
    .ninja_log, those under 3 s counted as hits, and the slowest."""
    try:
        result: dict[str, object] = {}
        if where == "cloud":
            if run_id is None:
                done = cloud.runs("build-apk", "main", 10, "completed")
                if not done:
                    raise BuildError("no finished Build APK on main")
                run_id = int(done[0]["databaseId"])
            result["run_id"] = run_id
            result["jobs"] = cloud.ccache_of_run(run_id)
        elif where == "local":
            result |= ccache.check_local(rebaseline).as_dict()
        else:
            raise BuildError("where is 'local' or 'cloud'")
        if build_dir:
            result["ninja"] = ccache.ninja_hits(build_dir)
        return result
    except BuildError as error:
        raise ToolError(guarded(error)) from error


@mcp.tool(annotations=LOCAL_READ)
def build_timings(build_dir: str = "build-max",
                  top: int = 10) -> dict[str, object]:
    """The last local build's slowest compiles (unity blocks) from
    `<build_dir>/.ninja_log`, and how many objects took under 3 s (ccache
    hits). Build dirs (all in build/): build-no-op, build-max, build-debug,
    build-relwithdebinfo, build-termux-max…"""
    try:
        return ccache.ninja_hits(build_dir, top)
    except BuildError as error:
        raise ToolError(guarded(error)) from error


@mcp.tool(annotations=READ)
def cloud_runs(workflow: str | None = None, branch: str | None = None,
               status: str | None = None,
               limit: int = 8) -> list[dict[str, Any]]:
    """The newest GitHub Actions runs (optionally of one workflow file such
    as "build-apk", "tests", "x11", "tidy", a branch, or a status like
    "in_progress"), each with its variant (release, debug, relDbg)."""
    try:
        return cloud.runs(workflow, branch, limit, status)
    except (BuildError, KeyError) as error:
        raise ToolError(guarded(error)) from error


@mcp.tool(annotations=READ)
def cloud_run(run_id: int, log_lines: int = 60) -> dict[str, Any]:
    """One run read as the skills say: each job's steps with durations,
    the failed steps, the annotations (a timeout shows only there), the
    failed log's telling lines, and the known failures from the skills'
    tables that fit them."""
    try:
        return cloud.detail(run_id, log_lines)
    except BuildError as error:
        raise ToolError(guarded(error)) from error


@mcp.tool(annotations=SPEND)
def cloud_dispatch(workflow: str, ref: str = "main",
                   variant: str | None = None, lint_only: bool = False,
                   tour: str | None = None, tidy_fix: bool = False,
                   replace_running: bool = False) -> dict[str, Any]:
    """Dispatch a workflow (spends Actions minutes): "build-apk" (variant
    release|debug|relDbg, lint_only), "tests", "x11" (tour), "tidy"
    (tidy_fix; ~19 min, only when asked), "build-termux" (variant),
    "warm-caches" (only after the caches were cleared). Refuses when a run
    of the same concurrency group is active (it would be cancelled) unless
    replace_running. Returns the new run."""
    inputs: dict[str, str] = {}
    if variant:
        inputs["variant"] = variant
    if lint_only:
        inputs["lint_only"] = "true"
    if tour:
        inputs["tour"] = tour
    if tidy_fix:
        inputs["tidy_fix"] = "true"
    try:
        return cloud.dispatch(workflow, ref, inputs, replace_running)
    except (BuildError, KeyError) as error:
        raise ToolError(guarded(error)) from error


@mcp.tool(annotations=READ)
async def cloud_wait(run_id: int, max_seconds: int = 240,
                     ctx: Context | None = None) -> dict[str, Any]:
    """Wait for a run by polling its status (at most 300 s here). If it is
    still going, the answer has background_command: run it with Bash
    run_in_background to be woken when the run ends (it also sends a
    Termux notification)."""

    async def progress(done: float, total: float, message: str) -> None:
        if ctx is not None:
            await ctx.report_progress(done, total, message)

    try:
        return await cloud.wait(run_id, max_seconds, progress)
    except BuildError as error:
        raise ToolError(guarded(error)) from error


@mcp.tool(annotations=READ)
def cloud_caches() -> dict[str, Any]:
    """The Actions caches grouped by prefix (ccache per preset, vcpkg,
    apt, Qt, builddir-*), their size against the 10 GB budget. Read-only:
    deleting caches is the user's call."""
    try:
        return cloud.caches()
    except BuildError as error:
        raise ToolError(guarded(error)) from error


@mcp.tool(annotations=READ)
def push_check() -> dict[str, Any]:
    """Before a push: the commits and files it would send, the workflows
    those files start (each workflow's own branch and path filters), and
    the active runs of the same concurrency groups it would cancel.
    Pushes nothing."""
    try:
        return cloud.push_check()
    except BuildError as error:
        raise ToolError(guarded(error)) from error


@mcp.tool(annotations=LOCAL_READ)
def diagnose(text: str) -> list[dict[str, Any]]:
    """Match a log excerpt, an annotation or a description against the
    known failures in the build skills' tables (cloud-builds, cloud-tests,
    build-optimization), best first, with the cause and the fix."""
    return [{"skill": m.issue.skill, "symptom": m.issue.symptom,
             "cause": m.issue.cause, "fix": m.issue.fix,
             "score": m.score, "evidence": m.evidence,
             "strength": m.strength}
            for m in knowledge.diagnose(text)]


@mcp.tool(annotations=ToolAnnotations(read_only_hint=False,
                                      destructive_hint=False,
                                      open_world_hint=False))
def notify(text: str) -> str:
    """Tell the user something through a Termux notification on the phone
    (one id: each replaces the last). Use it when a long wait ends."""
    return phone.notify(text)


@mcp.resource("owlview-build://skill/{name}", mime_type="text/markdown")
def skill(name: str) -> str:
    """A build skill's SKILL.md (cloud-builds, cloud-tests,
    build-optimization, pc-build), read from the repository."""
    return knowledge.skill_text(name)


if __name__ == "__main__":
    mcp.run("stdio")
