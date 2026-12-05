"""ccache, checked and diagnosed: the phone's (Termux's ccache, the one the
app builds with), the PC's, and the cloud's (the summary each workflow
prints after its build).

Locally `ccache --print-stats` gives every counter; the counters only ever
grow (the phone never zeroes them), so a snapshot taken before a build
(`local_build` takes one) turns them into that build's own numbers."""

from __future__ import annotations

import json
import re
import shlex
import time
from dataclasses import dataclass, field
from pathlib import Path

from .repo import LOGS, ROOT, BuildError, on_phone, run

TERMUX_ENV = ("P=/data/data/com.termux/files/usr; "
              "export PATH=$P/bin:/system/bin; ")

# The counters that are errors or refusals, with what each means here.
REASONS = {
    "could_not_use_precompiled_header":
        "ccache refused a compile that uses the PCH. It needs "
        "`CCACHE_SLOPPINESS` with pch_defines,time_macros in the compiler's "
        "environment and clang's -fno-pch-timestamp (CMakeLists.txt sets "
        "it). The presets put the sloppiness in their environment, which "
        "only `cmake --build --preset <p>` passes on: a bare `cmake --build "
        "build --target format|tidy|ast` or ninja run by hand compiles "
        "without it. Fix for good: `sloppiness = pch_defines,time_macros,"
        "include_file_mtime,include_file_ctime` in Termux's "
        "~/.config/ccache/ccache.conf (ask the user first)",
    "modified_input_file":
        "a source changed while it compiled (the auto-format step, or an "
        "editor saving): that object was not cached",
    "compiler_check_failed": "ccache couldn't run the compiler check",
    "could_not_find_compiler": "the compiler wasn't on PATH for ccache",
    "internal_error": "ccache itself failed",
    "bad_compiler_arguments": "arguments ccache couldn't parse",
    "unsupported_compiler_option": "an option ccache can't cache",
    "unsupported_code_directive": "a directive (e.g. __TIME__ without "
                                  "time_macros sloppiness) blocks caching",
    "unsupported_environment_variable": "an environment variable that "
                                        "blocks caching",
    "unsupported_source_language": "a source language ccache doesn't cache",
    "missing_cache_file": "a cache entry was gone when read",
    "bad_output_file": "ccache couldn't write an object",
    "disabled": "ccache was disabled (CCACHE_DISABLE)",
    "recache": "compiles forced past the cache (CCACHE_RECACHE)",
}

SUMMARY = re.compile(r"^\s*(Cacheable calls|Hits|Direct|Preprocessed|Misses|"
                     r"Uncacheable calls|Errors|Cache size \(GB\)):\s+"
                     r"([\d.]+)\s*/\s*([\d.]+)")
LOG_LINE = re.compile(r"^([^\t]+)\t([^\t]+)\t\S+Z (.*)$")
CACHE_KEY = re.compile(r"(Cache restored from key|Cache not found for input "
                       r"keys|Cache saved with key): (ccache-\S+)")
ENV_LINE = re.compile(r"^\s+(CCACHE_[A-Z_]+): (.*)$")


@dataclass
class Report:
    """A check's findings: numbers, then what they mean."""

    source: str
    numbers: dict[str, object] = field(default_factory=lambda: {})
    findings: list[str] = field(default_factory=lambda: [])
    settings: dict[str, str] = field(default_factory=lambda: {})

    def as_dict(self) -> dict[str, object]:
        """The report as JSON for the tool's answer."""
        return {"source": self.source, "numbers": self.numbers,
                "settings": self.settings, "findings": self.findings}


def ccache_cmd(args: str) -> list[str]:
    """A ccache command where the app is built: Termux's through `native`
    on the phone, the PC's own otherwise."""
    if on_phone():
        return ["native", "sh", "-c", TERMUX_ENV + "ccache " + args]
    return ["ccache", *shlex.split(args)]


def parse_print_stats(text: str) -> dict[str, int]:
    """`ccache --print-stats`: one `name<TAB>value` per line."""
    counters: dict[str, int] = {}
    for line in text.splitlines():
        name, _, value = line.partition("\t")
        if value.strip().isdigit():
            counters[name.strip()] = int(value)
    return counters


def parse_config(text: str) -> dict[str, str]:
    """`ccache --show-config`'s settings that don't come from the
    defaults: `(source) key = value`."""
    settings: dict[str, str] = {}
    for line in text.splitlines():
        match = re.match(r"^\((.+?)\) (\w+) = (.*)$", line)
        if match and match.group(1) != "default":
            settings[match.group(2)] = f"{match.group(3)} ({match.group(1)})"
    return settings


def local_counters() -> tuple[dict[str, int], dict[str, str]]:
    """The build machine's ccache counters and its non-default
    settings."""
    stats = run(ccache_cmd("--print-stats"), timeout=60)
    if not stats.ok:
        raise BuildError(f"ccache --print-stats failed: {stats.out}")
    config = run(ccache_cmd("--show-config"), timeout=60)
    return parse_print_stats(stats.out), parse_config(config.out)


def snapshot_path() -> str:
    """Where the baseline counters are kept."""
    return str(LOGS / f"ccache-baseline-{'phone' if on_phone() else 'pc'}"
               ".json")


def save_baseline(counters: dict[str, int] | None = None) -> None:
    """Keeps the counters now, so the next check shows only what came
    after (a build's own hits and misses)."""
    if counters is None:
        counters = local_counters()[0]
    LOGS.mkdir(exist_ok=True)
    with open(snapshot_path(), "w", encoding="utf-8") as out:
        json.dump({"time": time.time(), "counters": counters}, out)


def load_baseline() -> tuple[float, dict[str, int]] | None:
    """The saved baseline, if any."""
    try:
        with open(snapshot_path(), encoding="utf-8") as src:
            data = json.load(src)
        return float(data["time"]), {str(k): int(v) for k, v in
                                      data["counters"].items()}
    except (OSError, ValueError, KeyError):
        return None


def delta(now: dict[str, int], before: dict[str, int]) -> dict[str, int]:
    """now minus before, counter by counter (sizes are kept as now)."""
    kept = ("cache_size_kibibyte", "max_cache_size_kibibyte",
            "files_in_cache", "max_files_in_cache",
            "stats_updated_timestamp", "stats_zeroed_timestamp")
    return {name: value if name in kept else value - before.get(name, 0)
            for name, value in now.items()}


def percent(part: float, whole: float) -> float:
    """part of whole, in percent (0 when whole is 0)."""
    return round(100 * part / whole, 1) if whole else 0.0


def judge(counters: dict[str, int], report: Report) -> None:
    """What the counters say, in words, added to report."""
    direct = counters.get("direct_cache_hit", 0)
    pre = counters.get("preprocessed_cache_hit", 0)
    hits = counters.get("local_storage_hit", direct + pre)
    misses = counters.get("cache_miss", 0)
    calls = hits + misses
    rate = percent(hits, calls)
    report.numbers.update(hits=hits, misses=misses, hit_rate=rate,
                          direct_hits=direct, preprocessed_hits=pre)
    size = counters.get("cache_size_kibibyte", 0)
    limit = counters.get("max_cache_size_kibibyte", 0)
    if limit:
        report.numbers["cache_size_mib"] = round(size / 1024)
        report.numbers["cache_max_mib"] = round(limit / 1024)
    if calls == 0:
        report.findings.append("no compile went through ccache in this "
                               "window: nothing was built, or the build "
                               "didn't use the ccache launcher")
    elif rate >= 85:
        report.findings.append(f"healthy: {rate} % hits")
    elif rate < 50:
        report.findings.append(
            f"{rate} % hits: most compiles missed. Expected after a change "
            "to a header or the PCH, a compiler/NDK update, new flags or a "
            "cleared cache; otherwise suspect unity blocks that shifted "
            "(see build-optimization: a new file must open a block of its "
            "own) or a key that changes every build (timestamps, absolute "
            "paths: base_dir)")
    if hits and pre > 2 * direct:
        report.findings.append(
            f"{pre} preprocessed hits against {direct} direct: the direct "
            "mode keeps missing. Typical when only comments changed (the "
            "preprocessor drops them; a comment that changes the line count "
            "still misses through the line markers), or when "
            "include_file_mtime/include_file_ctime sloppiness is missing "
            "and the files' times changed (a fresh checkout)")
    if limit and size >= 0.9 * limit:
        report.findings.append(
            f"the cache is {percent(size, limit)} % full: old entries are "
            "being evicted, and hits lost with them; raise max_size")
    lifetime = counters.get("stats_zeroed_timestamp", 1) == 0 and \
        "window" not in report.numbers
    for name, meaning in REASONS.items():
        count = counters.get(name, 0)
        if count > 0:
            hedge = (" (a lifetime count: it may predate a fix; rebaseline, "
                     "build once through a preset and check again before "
                     "trusting this cause)" if lifetime else "")
            report.findings.append(f"{name} = {count}: {meaning}{hedge}")
    failed = counters.get("compile_failed", 0) + counters.get(
        "preprocessor_error", 0)
    if failed:
        report.findings.append(f"{failed} compiles failed (errors in the "
                               "code, not ccache's)")
    if lifetime:
        report.findings.append(
            "these are the totals since ccache started counting (never "
            "zeroed): pass rebaseline=true, build, and check again to see "
            "one build's own numbers")


def check_local(rebaseline: bool = False) -> Report:
    """The build machine's ccache: since the baseline when there is one
    (local_build saves one before each build), else its totals."""
    counters, settings = local_counters()
    report = Report("phone (Termux's ccache)" if on_phone() else "pc")
    report.settings = settings
    base = load_baseline()
    if base is not None:
        when, before = base
        report.numbers["window"] = ("since " + time.strftime(
            "%Y-%m-%d %H:%M", time.localtime(when)))
        judge(delta(counters, before), report)
        totals = Report("totals")
        judge(counters, totals)
        report.numbers["totals_hit_rate"] = totals.numbers["hit_rate"]
    else:
        judge(counters, report)
    sloppiness = settings.get("sloppiness", "")
    if "pch_defines" not in sloppiness:
        report.findings.append(
            "ccache.conf has no pch_defines/time_macros sloppiness: only "
            "builds run through a preset (its environment) can use the PCH "
            "with ccache")
    if rebaseline:
        save_baseline(counters)
        report.findings.append("baseline saved: the next check counts from "
                               "now")
    return report


def parse_cloud_log(log: str) -> list[Report]:
    """Each job's ccache summary in a run's log (`gh run view --log`),
    with the ccache cache it restored and its CCACHE_* settings."""
    reports: dict[str, Report] = {}
    env: dict[str, dict[str, str]] = {}
    for raw in log.splitlines():
        match = LOG_LINE.match(raw)
        if not match:
            continue
        job, text = match.group(1), match.group(3)
        report = reports.setdefault(job, Report(f"cloud job {job}"))
        key = CACHE_KEY.search(text)
        if key:
            report.numbers[{"Cache restored from key": "restored",
                            "Cache not found for input keys": "not_found",
                            "Cache saved with key": "saved"}[key.group(1)]] \
                = key.group(2)
        variable = ENV_LINE.match(text)
        if variable:
            env.setdefault(job, {})[variable.group(1)] = variable.group(2)
        summary = SUMMARY.match(text)
        if summary:
            name = summary.group(1).lower().replace(" ", "_").replace(
                "(gb)", "gb")
            if name in report.numbers and name in ("hits", "misses"):
                continue  # "Local storage:" repeats them.
            report.numbers[name] = float(summary.group(2))
            report.numbers[name + "_of"] = float(summary.group(3))
    found: list[Report] = []
    for job, report in reports.items():
        if "hits" not in report.numbers:
            continue
        report.settings = env.get(job, {})
        cloud_judge(report)
        found.append(report)
    return found


def cloud_judge(report: Report) -> None:
    """What a cloud job's summary says (fewer counters than locally)."""
    n = report.numbers
    hits = float(cast_num(n.get("hits")))
    calls = float(cast_num(n.get("hits_of")))
    direct = float(cast_num(n.get("direct")))
    pre = float(cast_num(n.get("preprocessed")))
    n["hit_rate"] = percent(hits, calls)
    counters = {"direct_cache_hit": int(direct),
                "preprocessed_cache_hit": int(pre),
                "local_storage_hit": int(hits),
                "cache_miss": int(calls - hits),
                "stats_zeroed_timestamp": 1}  # The workflows zero first.
    size = cast_num(n.get("cache_size_gb"))
    limit = cast_num(n.get("cache_size_gb_of"))
    if limit:
        counters["cache_size_kibibyte"] = int(size * 1024 * 1024)
        counters["max_cache_size_kibibyte"] = int(limit * 1024 * 1024)
    judge(counters, report)
    if "not_found" in n and "restored" not in n:
        report.findings.insert(0, "no ccache cache was restored (a cold "
                                  "run): every compile misses; judge the "
                                  "next run")
    elif "restored" in n:
        report.findings.append(f"restored {n['restored']}")
    if "saved" not in n:
        report.findings.append(
            "this job saved no ccache cache (it failed or was cancelled "
            "before the save step): the next run starts from the older one")
    uncacheable = cast_num(n.get("uncacheable_calls"))
    if uncacheable:
        report.findings.append(
            f"{int(uncacheable)} uncacheable calls: run `ccache "
            "--show-stats -v` in the workflow to see why (the summary has "
            "no reasons)")


def cast_num(value: object) -> float:
    """A number from the report's numbers (0 when absent)."""
    return float(value) if isinstance(value, (int, float)) else 0.0


def build_path(build_dir: str) -> Path:
    """A build dir by its name (build-max, build-no-op) or its path
    (build/build-max): every one is in build/ since 2026-12-03, and the
    everyday one, build/ before, is build/build-no-op."""
    name = build_dir.strip("/")
    if name == "build":
        name = "build-no-op"
    if not name.startswith("build/"):
        name = f"build/{name}"
    return ROOT / name


def ninja_hits(build_dir: str, top: int = 8) -> dict[str, object]:
    """The last build in `<build_dir>/.ninja_log`: its compiles under 3 s
    (ccache hits, as the build-optimization skill measures), and the top
    slowest of the others."""
    path = build_path(build_dir) / ".ninja_log"
    if not path.exists():
        raise BuildError(f"no {path}: that build dir hasn't been built here")
    entries: list[tuple[int, int, str]] = []
    for line in path.read_text(errors="replace").splitlines():
        if line.startswith("#"):
            continue
        parts = line.split("\t")
        if len(parts) >= 4 and parts[0].isdigit() and parts[1].isdigit():
            entries.append((int(parts[0]), int(parts[1]), parts[3]))
    # Ninja writes an entry when its command ends, so within one run the
    # end times only grow; each run restarts its clock at 0. The last build
    # begins at the last entry whose end is lower than the one before it.
    start = 0
    for i in range(1, len(entries)):
        if entries[i][1] < entries[i - 1][1]:
            start = i
    last = [entry for entry in entries[start:] if entry[2].endswith(".o")]
    fast = [entry for entry in last if entry[1] - entry[0] < 3000]
    slow = sorted((entry for entry in last if entry[1] - entry[0] >= 3000),
                  key=lambda entry: entry[0] - entry[1])
    return {"build_dir": build_dir, "objects": len(last),
            "under_3s_likely_hits": len(fast),
            "compiled": len(slow),
            "slowest": [f"{(e[1] - e[0]) / 1000:.1f}s {e[2]}"
                        for e in slow[:max(1, min(top, 50))]]}
