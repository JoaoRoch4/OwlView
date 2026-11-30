"""GitHub Actions through gh, as the cloud-builds skill does it: runs
listed and read (steps, annotations, the failed log, the known failures
that fit), dispatched without cancelling what someone waits for, waited for
by polling the status (never `gh run watch`), the caches, and what a push
would start and cancel."""

from __future__ import annotations

import json
import re
import shlex
import time
from collections import defaultdict
from datetime import datetime
from typing import Any, cast

from . import ccache, knowledge, workflows
from .repo import BuildError, branch, need, run, slug, strip_ansi

RUN_FIELDS = ("databaseId,workflowName,displayTitle,event,status,conclusion,"
              "headBranch,createdAt,updatedAt,url")
ACTIVE = ("in_progress", "queued", "waiting", "pending", "requested")
LOG_SIGNS = re.compile(
    r"error:|FAILED:|FAIL!|Loc:|Actual|Expected|No space left|exceeded the "
    r"maximum|to fix|Re-running CMake|Restored 0 package|suitable version of "
    r"cmake|startup_failure|##\[error\]")
CACHE_LIMIT_BYTES = 10 * 1024 ** 3


def gh_json(args: list[str], timeout: float = 60) -> Any:
    """A gh command's JSON output."""
    return json.loads(need(["gh", *args], timeout) or "null")


def runs(workflow: str | None = None, branch_name: str | None = None,
         limit: int = 8, status: str | None = None) -> list[dict[str, Any]]:
    """The newest runs, optionally of one workflow, branch or status."""
    args = ["run", "list", "--limit", str(max(1, min(limit, 50))), "--json",
            RUN_FIELDS]
    if workflow:
        args += ["--workflow", workflows.by_file(workflow).file]
    if branch_name:
        args += ["--branch", branch_name]
    if status:
        args += ["--status", status]
    found = cast(list[dict[str, Any]], gh_json(args))
    for item in found:
        item["variant"] = workflows.variant_of_title(
            str(item.get("displayTitle", "")))
    return found


def seconds(start: str | None, end: str | None) -> int | None:
    """The seconds between two of GitHub's timestamps."""
    if not start or not end or start.startswith("0001"):
        return None
    begin = datetime.fromisoformat(start.replace("Z", "+00:00"))
    finish = datetime.fromisoformat(end.replace("Z", "+00:00"))
    return int((finish - begin).total_seconds())


def jobs(run_id: int) -> list[dict[str, Any]]:
    """A run's jobs, each with its steps' status and duration."""
    data = gh_json(["run", "view", str(run_id), "--json", "jobs"])
    out: list[dict[str, Any]] = []
    for job in cast(list[dict[str, Any]], data["jobs"]):
        steps = cast(list[dict[str, Any]], job.get("steps", []))
        out.append({
            "id": job.get("databaseId"), "name": job.get("name"),
            "status": job.get("status"), "conclusion": job.get("conclusion"),
            "seconds": seconds(job.get("startedAt"), job.get("completedAt")),
            "current": [s["name"] for s in steps
                        if s.get("status") == "in_progress"],
            "failed": [s["name"] for s in steps
                       if s.get("conclusion") == "failure"],
            "steps": [f"{s.get('conclusion') or s.get('status')} "
                      f"{seconds(s.get('startedAt'), s.get('completedAt'))}s "
                      f"{s['name']}" for s in steps]})
    return out


def job_annotations(job_id: int) -> list[str]:
    """A job's annotations (a timeout shows only here)."""
    result = run(["gh", "api", f"repos/{slug()}/check-runs/{job_id}/"
                  "annotations"], timeout=60)
    if not result.ok:
        return []
    return [f"{a.get('annotation_level')}: {a.get('message')}"
            for a in cast(list[dict[str, Any]], json.loads(result.out))]


def detail(run_id: int, log_lines: int = 60) -> dict[str, Any]:
    """A run read the way the skills say: status, each job's steps and
    timings, the annotations, the failed log's telling lines, and the
    known failures they fit."""
    info = cast(dict[str, Any], gh_json(
        ["run", "view", str(run_id), "--json",
         "status,conclusion,displayTitle,workflowName,headBranch,headSha,"
         "event,createdAt,updatedAt,url"]))
    info["jobs"] = jobs(run_id)
    notes: list[str] = []
    for job in info["jobs"]:
        if job["conclusion"] not in (None, "success", "skipped"):
            job["annotations"] = job_annotations(int(job["id"]))
            notes += job["annotations"]
    excerpt: list[str] = []
    if info["status"] == "completed" and info["conclusion"] != "success":
        log = run(["gh", "run", "view", str(run_id), "--log-failed"],
                  timeout=300)
        excerpt = [strip_ansi(line) for line in log.out.splitlines()
                   if LOG_SIGNS.search(line)][-max(5, min(log_lines, 300)):]
    elif info["status"] != "completed":
        notes.append("still running: logs come only after the job ends")
    if info["conclusion"] == "cancelled" and not any(
            "maximum execution time" in note for note in notes):
        notes.append("cancelled with no timeout annotation: probably a newer "
                     "run of the same concurrency group replaced it")
    info["failed_log"] = excerpt
    matches = knowledge.diagnose("\n".join(notes + excerpt))
    info["known_failures"] = [
        {"skill": m.issue.skill, "symptom": m.issue.symptom,
         "cause": m.issue.cause, "fix": m.issue.fix, "evidence": m.evidence,
         "strength": m.strength}
        for m in matches]
    info["notes"] = notes
    return info


def ccache_of_run(run_id: int) -> list[dict[str, object]]:
    """The ccache summary of every job of a run, judged."""
    log = run(["gh", "run", "view", str(run_id), "--log"], timeout=300)
    if not log.ok:
        raise BuildError(f"no log for run {run_id} (logs come only after "
                         f"the job ends): {log.out[-500:]}")
    reports = ccache.parse_cloud_log(log.out)
    if not reports:
        raise BuildError(f"run {run_id} printed no ccache summary (it "
                         "failed before the build, or this workflow doesn't "
                         "use ccache)")
    return [report.as_dict() for report in reports]


def group_conflicts(workflow: workflows.Workflow, ref: str,
                    variant: str) -> list[dict[str, Any]]:
    """The active runs a new run of workflow on ref would cancel (the same
    concurrency group)."""
    if workflow.group is None:
        return []
    group = workflow.group_for(ref, variant)
    found: list[dict[str, Any]] = []
    for item in runs(workflow.file, ref, limit=20):
        if item["status"] not in ACTIVE:
            continue
        if workflow.group_for(ref, str(item["variant"])) == group:
            found.append(item)
    return found


def dispatch(workflow_file: str, ref: str, inputs: dict[str, str],
             replace_running: bool) -> dict[str, Any]:
    """`gh workflow run`, refusing to cancel a run of the same group unless
    asked; returns the new run once it shows up."""
    workflow = workflows.by_file(workflow_file)
    unknown = sorted(set(inputs) - set(workflow.inputs))
    if unknown:
        raise BuildError(f"{workflow.file} has no input {', '.join(unknown)}"
                         f" (it has: {', '.join(workflow.inputs) or 'none'})")
    variant = inputs.get("variant", "release")
    conflicts = group_conflicts(workflow, ref, variant)
    if conflicts and not replace_running:
        ids = ", ".join(str(c["databaseId"]) for c in conflicts)
        raise BuildError(f"run {ids} of the same group is going on: a new one "
                         "cancels it (cancel-in-progress). If someone waits "
                         "for it, wait (cloud_wait); else replace_running=true")
    before = time.time()
    args = ["workflow", "run", workflow.file, "--ref", ref]
    for name, value in inputs.items():
        args += ["-f", f"{name}={value}"]
    need(["gh", *args])
    for _ in range(15):  # GitHub lists it a few seconds later.
        time.sleep(3)
        for item in runs(workflow.file, ref, limit=5):
            created = datetime.fromisoformat(
                str(item["createdAt"]).replace("Z", "+00:00")).timestamp()
            if item["event"] == "workflow_dispatch" and \
                    created >= before - 10 and item["variant"] == variant:
                return {"run": item, "cancelled": [c["databaseId"]
                                                   for c in conflicts]}
    return {"run": None, "note": "dispatched, but the run didn't show up in "
            f"45 s: `gh run list --workflow {workflow.file} --limit 3`"}


def wait_command(run_id: int) -> str:
    """A shell loop for Bash's run_in_background: polls the status (never
    `gh run watch`, whose exit lied mid-run), then notifies on the phone."""
    notify = ("native sh -c " + shlex.quote(
        "P=/data/data/com.termux/files/usr; PATH=$P/bin:/system/bin; "
        "termux-notification --id claude-builds --title 'Claude: builds' "
        f"--content \"run {run_id}: $C\" --priority high") +
              " 2>/dev/null || true")
    return (f"while [ \"$(gh run view {run_id} --json status --jq .status)\" "
            f"!= completed ]; do sleep 60; done; C=$(gh run view {run_id} "
            f"--json conclusion --jq .conclusion); export C; {notify}; "
            "echo \"$C\"")


async def wait(run_id: int, max_seconds: int, progress: Any) -> dict[str, Any]:
    """Polls a run every 20 s for at most max_seconds (capped at 300: an
    MCP call can't wake Claude later, a background Bash job can)."""
    import anyio
    limit = max(0, min(max_seconds, 300))
    start = time.time()
    while True:
        info = cast(dict[str, Any], gh_json(
            ["run", "view", str(run_id), "--json",
             "status,conclusion,displayTitle,workflowName,url"]))
        if info["status"] == "completed":
            return info
        elapsed = time.time() - start
        if elapsed >= limit:
            info["jobs"] = [{"name": job["name"], "current": job["current"]}
                            for job in jobs(run_id)]
            info["background_command"] = wait_command(run_id)
            info["note"] = ("still running: run background_command with "
                            "Bash run_in_background to be woken when it ends")
            return info
        await progress(elapsed, limit, f"{info['status']} "
                       f"({int(elapsed)} s)")
        await anyio.sleep(min(20, limit - elapsed))


def caches() -> dict[str, Any]:
    """The Actions caches grouped by prefix, against the 10 GB budget."""
    data = cast(list[dict[str, Any]], gh_json(
        ["cache", "list", "--limit", "200", "--json",
         "key,sizeInBytes,lastAccessedAt,ref"]))
    groups: dict[str, list[dict[str, Any]]] = defaultdict(list)
    for item in data:
        key = str(item["key"])
        prefix = re.sub(r"(-[0-9a-f]{7,}|-\d+)+$", "", key)
        groups[prefix].append(item)
    total = sum(int(item["sizeInBytes"]) for item in data)
    out: list[dict[str, Any]] = []
    for prefix, items in sorted(groups.items(),
                                key=lambda kv: -sum(int(i["sizeInBytes"])
                                                    for i in kv[1])):
        size = sum(int(i["sizeInBytes"]) for i in items)
        newest = max(str(i["lastAccessedAt"]) for i in items)
        out.append({"prefix": prefix, "entries": len(items),
                    "mib": round(size / 1024 ** 2), "last_used": newest,
                    "refs": sorted({str(i["ref"]) for i in items})})
    notes: list[str] = []
    name = slug().split("/")[-1]
    stale = [item for item in data
             if (m := re.search(r"/home/runner/work/([^/]+)/", str(item["key"])))
             and m.group(1) != name]
    if stale:
        mib = round(sum(int(i["sizeInBytes"]) for i in stale) / 1024 ** 2)
        notes.append(f"{len(stale)} caches ({mib} MiB) have another "
                     f"repository's folder in their key (from before the "
                     f"rename to {name}): no run can hit them again; "
                     "deleting them is the user's call")
    if any(group["entries"] > 1 for group in out):
        notes.append("some prefixes keep several entries: "
                     ".github/prune-caches.sh keeps the newest of each "
                     "(deleting is the user's call)")
    if total > CACHE_LIMIT_BYTES:
        notes.append("over the 10 GB budget: GitHub is evicting the least "
                     "recently used caches, live ones included")
    elif total > 0.9 * CACHE_LIMIT_BYTES:
        notes.append("over 90 % of the 10 GB budget: GitHub evicts the "
                     "oldest next")
    return {"total_mib": round(total / 1024 ** 2),
            "budget_mib": CACHE_LIMIT_BYTES // 1024 ** 2,
            "groups": out, "notes": notes}


def push_check() -> dict[str, Any]:
    """What `git push` of the current branch would do: the commits and
    files it sends, the workflows it starts (their own filters) and the
    active runs it would cancel. Read-only: it pushes nothing."""
    current = branch()
    run(["git", "fetch", "--quiet", "origin"], timeout=120)
    upstream = f"origin/{current}"
    if not run(["git", "rev-parse", "--verify", "--quiet",
                upstream]).ok:
        upstream = "origin/main"  # A new branch: GitHub compares with it.
    commits = need(["git", "log", "--oneline", f"{upstream}..HEAD"])
    files = [f for f in need(["git", "diff", "--name-only",
                              f"{upstream}...HEAD"]).splitlines() if f]
    dirty = need(["git", "status", "--porcelain"])
    started: list[dict[str, Any]] = []
    cancels: list[dict[str, Any]] = []
    for workflow in workflows.load():
        hit = workflow.pushed_by(current, files)
        if not hit:
            continue
        started.append({"workflow": workflow.file, "because": hit[:5]})
        cancels += [{"workflow": workflow.file, "run": c["databaseId"],
                     "title": c["displayTitle"], "status": c["status"]}
                    for c in group_conflicts(workflow, current, "release")]
    advice: list[str] = []
    if not commits:
        advice.append("nothing to push")
    if cancels:
        advice.append("a push cancels the runs listed in would_cancel: if "
                      "someone waits for one (an APK to install), commit "
                      "now and push after it ends (cloud_wait)")
    if dirty:
        advice.append("uncommitted changes are not part of the push")
    return {"branch": current, "compared_with": upstream,
            "commits": commits.splitlines(), "files": len(files),
            "would_start": started, "would_cancel": cancels,
            "uncommitted": dirty.splitlines()[:20], "advice": advice}
