"""The Actions caches, judged without the network."""

from __future__ import annotations

import unittest
from unittest import mock

from buildmcp import cloud

GIB = 1024 ** 3
CACHES = [
    {"key": "ccache-android-ci-max-ndk30-111", "sizeInBytes": GIB,
     "lastAccessedAt": "2026-11-29T10:00:00Z", "ref": "refs/heads/main"},
    {"key": "ccache-android-ci-max-ndk30-222", "sizeInBytes": GIB,
     "lastAccessedAt": "2026-11-29T11:00:00Z", "ref": "refs/heads/main"},
    {"key": "qt-/home/runner/work/oldname/Qt-6.12.1", "sizeInBytes": 9 * GIB,
     "lastAccessedAt": "2026-11-20T11:00:00Z", "ref": "refs/heads/main"},
]


class CachesTest(unittest.TestCase):
    def test_groups_stale_and_budget(self) -> None:
        with mock.patch.object(cloud, "gh_json", return_value=CACHES), \
                mock.patch.object(cloud, "slug", return_value="me/OwlView"):
            found = cloud.caches()
        self.assertEqual(found["total_mib"], 11 * 1024)
        ccache = [g for g in found["groups"]
                  if g["prefix"] == "ccache-android-ci-max-ndk30"]
        self.assertEqual(ccache[0]["entries"], 2)
        notes = "\n".join(found["notes"])
        self.assertIn("1 caches (9216 MiB) have another repository", notes)
        self.assertIn("over the 10 GB budget", notes)


if __name__ == "__main__":
    unittest.main()
