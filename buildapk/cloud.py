"""--cloud: GitHub Actions builds the APK; its run followed and its log kept."""

from __future__ import annotations

import json
import re
import shutil
import time

from .common import Failure, capture, step, stream
from .runlog import LOGS
from .targets import ARTIFACT, CLOUD, WORKFLOW


# gh run watch, piped, prints the whole table again at every refresh; a
# step's line is "  <mark> <name>": ✓ done, X failed, * running or waiting.
WATCH_STEP = re.compile(r"^ {2}(\S) (.+)$")


WATCH_SKIP = ("Refreshing run status", "Triggered via")


class CloudBuild:
    """--cloud: the APK of the commit on GitHub's main, built by GitHub
    Actions, its run followed and its log kept; the phone signs it."""

    @staticmethod
    def git_out(*args: str) -> str:
        """A git command's output in the project, stripped ("" on failure)."""
        code, out = capture(["git", *args], timeout=120)
        return out.strip() if code == 0 else ""

    @classmethod
    def build(cls) -> None:
        """The APK of the commit on GitHub's main, built by GitHub Actions
        (WORKFLOW): its run for that commit (the push started one), else one
        started now; watched to its end, its unsigned APK downloaded into
        build-cloud/. Runs in the container, where gh is; the phone signs it."""
        if shutil.which("gh") is None:
            raise Failure("--cloud needs gh (GitHub's CLI), logged in")
        with step("cloud: the commit"):
            capture(["git", "fetch", "-q", "origin"], timeout=120)
            remote = cls.git_out("rev-parse", "origin/main")
            local = cls.git_out("rev-parse", "HEAD")
            if not remote:
                raise Failure("no origin/main: is the remote there?")
            if local != remote:
                print(f"(GitHub's main is {remote[:7]}, here HEAD is {local[:7]}: "
                      "the cloud builds GitHub's; push to build yours)")
            if cls.git_out("status", "--porcelain", "--untracked-files=no"):
                print("(uncommitted changes here are not in the cloud build)")
            print(f"main = {remote[:7]} "
                  f"{cls.git_out('log', '-1', '--format=%s', remote)}")

        def runs() -> list[dict]:
            _, out = capture(["gh", "run", "list", "--workflow", WORKFLOW,
                              "--commit", remote, "--limit", "5", "--json",
                              "databaseId,status,conclusion"], timeout=60)
            try:
                return json.loads(out or "[]")
            except ValueError:
                return []

        with step("cloud: the run"):
            found = [run for run in runs()
                     if run.get("conclusion") in ("", None, "success")]
            if not found:
                # None yet (the push's paths had no app file), or only failed or
                # cancelled ones: a new one.
                code, out = capture(["gh", "workflow", "run", WORKFLOW,
                                     "--ref", "main"], timeout=60)
                if code != 0:
                    raise Failure(f"gh workflow run failed: {out.strip()}")
                for _ in range(30):  # It takes a few seconds to be listed.
                    time.sleep(3)
                    found = [run for run in runs()
                             if run.get("conclusion") in ("", None)]
                    if found:
                        break
                if not found:
                    raise Failure("the new run didn't show up; see "
                                  f"`gh run list --workflow {WORKFLOW}`")
            run_id = str(found[0]["databaseId"])
            print(f"run {run_id} ({found[0].get('status')})")
        with step("cloud: the build"):
            watched = cls.watch(run_id)
            cls.log(run_id, failed=watched != 0)
            if watched != 0:
                raise Failure(f"the cloud build failed (above; the whole log in "
                              f"{LOGS}/cloud-{run_id}.log)")
        with step("cloud: download"):
            folder = CLOUD.unsigned_apk.parent
            shutil.rmtree(folder, ignore_errors=True)
            folder.mkdir(parents=True)
            if capture(["gh", "run", "download", run_id, "--name", ARTIFACT,
                        "--dir", str(folder)], timeout=600)[0] != 0:
                raise Failure(f"couldn't download {ARTIFACT} of run {run_id}")
            if not CLOUD.unsigned_apk.exists():
                raise Failure(f"no {CLOUD.unsigned_apk.name} in the artifact")
            size_mb = CLOUD.unsigned_apk.stat().st_size / 1e6
            print(f"{CLOUD.unsigned_apk} ({size_mb:.1f} MB, unsigned)")

    @staticmethod
    def watch(run_id: str, interval: int = 15) -> int:
        """Follows the run to its end, printing only what changed: each step as
        it ends, with the time and how long it took, so the terminal and the
        run's log get a timeline, not the table over and over. Returns gh's
        exit code (not 0 when the run failed)."""
        marks: dict[str, str] = {}
        seen: set[str] = set()
        started = {"at": time.monotonic()}

        def show(line: str) -> bool:
            text = line.rstrip("\n")
            if match := WATCH_STEP.match(text):
                mark, name = match.groups()
                if marks.get(name) == mark:
                    return False
                marks[name] = mark
                if mark == "*":  # Running or waiting: the end is what counts.
                    return False
                now = time.monotonic()
                took = now - started["at"]
                started["at"] = now
                print(f"{time.strftime('%H:%M:%S')} {mark} {name} ({took:.0f} s)",
                      flush=True)
                return False
            if not text.strip() or text.startswith(WATCH_SKIP) or text in seen:
                return False
            seen.add(text)
            return True

        print(f"(every {interval} s, each step as it ends)", flush=True)
        return stream(["gh", "run", "watch", run_id, "--exit-status",
                       "--interval", str(interval)], show=show)[0]

    @staticmethod
    def log(run_id: str, failed: bool, tail: int = 60) -> None:
        """The run's whole log, as GitHub's site shows it (each line as
        "job<TAB>step<TAB>time text"), into logs/cloud-<run>.log; on a failure
        the end of the failed steps' too. GitHub hands logs out only once a job
        is over: while it runs, the site streams them, the API doesn't."""
        LOGS.mkdir(exist_ok=True)
        path = LOGS / f"cloud-{run_id}.log"
        code, out = capture(["gh", "run", "view", run_id, "--log"], timeout=300)
        if code == 0:
            path.write_text(out)
            print(f"the cloud's log: {path} ({len(out.splitlines())} lines)")
        else:
            print(f"no log for run {run_id} yet: {out.strip()[:200]}")
        if failed:
            _, out = capture(["gh", "run", "view", run_id, "--log-failed"],
                             timeout=300)
            print(f"\n==> the failed steps (their last {tail} lines)")
            for line in out.splitlines()[-tail:]:
                print(f"  {line}")
