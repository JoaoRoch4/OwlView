"""ccache's numbers, read and judged: Termux's --print-stats, the cloud's
summary, a baseline window, and .ninja_log."""

from __future__ import annotations

import tempfile
import unittest
from pathlib import Path
from unittest import mock

from buildmcp import ccache

PRINT_STATS = """\
cache_miss\t6265
cache_size_kibibyte\t629852
could_not_use_precompiled_header\t266
direct_cache_hit\t1776
local_storage_hit\t1986
max_cache_size_kibibyte\t5242880
modified_input_file\t1
preprocessed_cache_hit\t210
stats_zeroed_timestamp\t0
"""

CLOUD_LOG = (
    "apk\tUNKNOWN STEP\t2026-11-29T23:20:00.1Z Cache restored from key: "
    "ccache-android-ci-max-ndk30-1\n"
    "apk\tUNKNOWN STEP\t2026-11-29T23:41:48.2Z   CCACHE_SLOPPINESS: "
    "pch_defines,time_macros\n"
    "apk\tUNKNOWN STEP\t2026-11-29T23:44:55.9Z Cacheable calls:   107 / 107 "
    "(100.0%)\n"
    "apk\tUNKNOWN STEP\t2026-11-29T23:44:55.9Z   Hits:             22 / 107 "
    "(20.56%)\n"
    "apk\tUNKNOWN STEP\t2026-11-29T23:44:55.9Z     Direct:          3 /  22 "
    "(13.64%)\n"
    "apk\tUNKNOWN STEP\t2026-11-29T23:44:55.9Z     Preprocessed:   19 /  22 "
    "(86.36%)\n"
    "apk\tUNKNOWN STEP\t2026-11-29T23:44:55.9Z   Misses:           85 / 107 "
    "(79.44%)\n"
    "apk\tUNKNOWN STEP\t2026-11-29T23:44:55.9Z Local storage:\n"
    "apk\tUNKNOWN STEP\t2026-11-29T23:44:55.9Z   Cache size (GB): 0.4 / 1.0 "
    "(40.74%)\n"
    "apk\tUNKNOWN STEP\t2026-11-29T23:44:55.9Z   Hits:             22 / 107 "
    "(20.56%)\n"
    "apk\tUNKNOWN STEP\t2026-11-29T23:44:56.0Z Cache saved with key: "
    "ccache-android-ci-max-ndk30-2\n")


class CcacheTest(unittest.TestCase):
    def test_print_stats(self) -> None:
        counters = ccache.parse_print_stats(PRINT_STATS)
        self.assertEqual(counters["could_not_use_precompiled_header"], 266)

    def test_config_keeps_non_defaults(self) -> None:
        config = ccache.parse_config(
            "(default) absolute_paths_in_stderr = false\n"
            "(/home/x/.config/ccache/ccache.conf) sloppiness = pch_defines\n")
        self.assertEqual(list(config), ["sloppiness"])

    def test_judge_names_the_pch_refusals(self) -> None:
        report = ccache.Report("phone")
        ccache.judge(ccache.parse_print_stats(PRINT_STATS), report)
        self.assertEqual(report.numbers["hit_rate"], 24.1)
        text = "\n".join(report.findings)
        self.assertIn("could_not_use_precompiled_header = 266", text)
        self.assertIn("--preset", text)
        self.assertIn("never zeroed", text)

    def test_delta_keeps_sizes(self) -> None:
        now = {"cache_miss": 10, "cache_size_kibibyte": 500}
        before = {"cache_miss": 4, "cache_size_kibibyte": 100}
        self.assertEqual(ccache.delta(now, before),
                         {"cache_miss": 6, "cache_size_kibibyte": 500})

    def test_cloud_summary(self) -> None:
        [report] = ccache.parse_cloud_log(CLOUD_LOG)
        numbers = report.numbers
        self.assertEqual(numbers["hit_rate"], 20.6)
        self.assertEqual(numbers["restored"], "ccache-android-ci-max-ndk30-1")
        self.assertEqual(report.settings["CCACHE_SLOPPINESS"],
                         "pch_defines,time_macros")
        text = "\n".join(report.findings)
        self.assertIn("19 preprocessed hits against 3 direct", text)
        self.assertNotIn("saved no ccache", text)

    def test_cold_cloud_run(self) -> None:
        log = CLOUD_LOG.replace("Cache restored from key",
                                "Cache not found for input keys")
        [report] = ccache.parse_cloud_log(log)
        self.assertIn("cold run", report.findings[0])

    def test_ninja_last_build_only(self) -> None:
        with tempfile.TemporaryDirectory() as folder:
            build = Path(folder) / "build" / "b"
            build.mkdir(parents=True)
            (build / ".ninja_log").write_text(
                "# ninja log v7\n"
                "0\t9000\t1\told.o\th\n"
                "0\t500\t1\ta.o\th\n"  # A new ninja run: its clock restarts.
                "10\t8000\t1\tUnity_1.o\th\n"
                # Started before Unity_1.o ended: starts don't grow.
                "5\t8100\t1\tlib.so\th\n")
            with mock.patch.object(ccache, "ROOT", Path(folder)):
                found = ccache.ninja_hits("b")
        self.assertEqual(found["objects"], 2)
        self.assertEqual(found["under_3s_likely_hits"], 1)
        self.assertEqual(found["slowest"], ["8.0s Unity_1.o"])

    def test_build_path_in_build(self) -> None:
        """Every build dir is in build/; build is the everyday one."""
        with mock.patch.object(ccache, "ROOT", Path("/r")):
            self.assertEqual(ccache.build_path("build-max"),
                             Path("/r/build/build-max"))
            self.assertEqual(ccache.build_path("build/build-max"),
                             Path("/r/build/build-max"))
            self.assertEqual(ccache.build_path("build"),
                             Path("/r/build/build-no-op"))


if __name__ == "__main__":
    unittest.main()
