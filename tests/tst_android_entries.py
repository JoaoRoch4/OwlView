#!/usr/bin/env python3
# SPDX-License-Identifier: BSD-3-Clause
"""The app's entries in Android (AndroidManifest.xml's activity-aliases): each
opens PlayerActivity and carries the meta-data Qt's loader reads of the entry
started (without them the app dies when it was closed: "Download video",
2026-11-16), its name exists in both languages, and the places
PlayerActivity.kt knows are entries of the manifest.

    tst_android_entries.py <path to android/>
"""

from __future__ import annotations

import re
import sys
import unittest
import xml.etree.ElementTree as ET
from pathlib import Path

ANDROID = Path(sys.argv.pop(1)) if len(sys.argv) > 1 else Path(
    __file__).resolve().parents[1] / "android"

NS = "{http://schemas.android.com/apk/res/android}"
QT_META = {
    "android.app.lib_name",
    "android.app.arguments",
    "android.app.background_running",
}


def aliases() -> dict[str, ET.Element]:
    """The manifest's aliases by their class's name, without its package."""
    root = ET.parse(ANDROID / "AndroidManifest.xml").getroot()
    return {
        alias.attrib[NS + "name"].rsplit(".", 1)[1]: alias
        for alias in root.iter("activity-alias")
    }


def strings(folder: str, file: str = "activities.xml") -> set[str]:
    """The names of the strings in res/<folder>/<file>."""
    root = ET.parse(ANDROID / "res" / folder / file).getroot()
    return {string.attrib["name"] for string in root.iter("string")}


def mime_types(element: ET.Element) -> set[str]:
    """What an entry opens from a file or a content:// URI, by type."""
    return {
        data.attrib[NS + "mimeType"]
        for intent in element.iter("intent-filter")
        if any(d.get(NS + "scheme") == "content" for d in intent.iter("data"))
        for data in intent.iter("data") if NS + "mimeType" in data.attrib
    }


class TestAndroidEntries(unittest.TestCase):
    def test_the_entries_are_there(self) -> None:
        self.assertLessEqual(
            {"ShareDownload", "SharePlay", "ViewPicture", "PlayMusic",
             "Gallery", "Files", "WatchLink", "DownloadLink"}, set(aliases()))

    def test_each_opens_the_player_with_qts_meta_data(self) -> None:
        for name, alias in aliases().items():
            with self.subTest(entry=name):
                self.assertTrue(alias.attrib[NS + "targetActivity"].endswith(
                    ".PlayerActivity"))
                self.assertEqual("true", alias.attrib[NS + "exported"])
                self.assertEqual(QT_META, {
                    meta.attrib[NS + "name"]
                    for meta in alias.iter("meta-data")
                })

    def test_their_names_are_in_both_languages(self) -> None:
        # The aliases, and the quick settings tile, which is a service.
        root = ET.parse(ANDROID / "AndroidManifest.xml").getroot()
        used = {
            label.removeprefix("@string/")
            for entry in [*aliases().values(), *root.iter("service")]
            if (label := entry.get(NS + "label", "")).startswith("@string/")
        }
        self.assertTrue(used)
        self.assertEqual(used, strings("values"))
        self.assertEqual(used, strings("values-pt-rBR"))

    def test_the_notices_are_in_both_languages(self) -> None:
        # What the notifications and the phone's lock (ScreenLock.kt) say, and
        # what the Kotlin asks for.
        used = {
            name
            for source in (ANDROID / "src").rglob("*.kt")
            for name in re.findall(r"R\.string\.((?:adb|unlock)_\w+)", source.read_text())
        }
        self.assertTrue(used)
        self.assertEqual(used, strings("values", "notices.xml"))
        self.assertEqual(used, strings("values-pt-rBR", "notices.xml"))

    def test_a_kind_of_file_has_one_entry(self) -> None:
        root = ET.parse(ANDROID / "AndroidManifest.xml").getroot()
        player = next(root.iter("activity"))
        self.assertEqual({"video/*"}, mime_types(player))
        self.assertEqual({"audio/*"}, mime_types(aliases()["PlayMusic"]))
        pictures = mime_types(aliases()["ViewPicture"])
        self.assertIn("image/jpeg", pictures)
        self.assertTrue(all(kind.startswith("image/") for kind in pictures))

    def test_a_link_is_watched_or_downloaded(self) -> None:
        # The user, 2026-12-24: the choice in Android's sheet, not in the app.
        def filters(element: ET.Element) -> list[bytes]:
            return [ET.tostring(intent).strip()
                    for intent in element.iter("intent-filter")]

        watch = filters(aliases()["WatchLink"])
        self.assertGreater(len(watch), 5)
        self.assertEqual(watch, filters(aliases()["DownloadLink"]))
        # And in no third entry: only a type of its own, the script's.
        root = ET.parse(ANDROID / "AndroidManifest.xml").getroot()
        web = [
            intent for intent in next(root.iter("activity")).iter("intent-filter")
            if any(d.get(NS + "scheme") == "https" for d in intent.iter("data"))
        ]
        self.assertEqual(["${OWL_LINK_TYPE}"], [
            data.attrib[NS + "mimeType"]
            for intent in web for data in intent.iter("data")
            if NS + "mimeType" in data.attrib
        ])
        self.assertEqual(1, len(web))

    def test_the_players_places_are_entries(self) -> None:
        source = next(ANDROID.glob("src/**/PlayerActivity.kt")).read_text(
            encoding="utf-8")
        places = dict(re.findall(r'\bEntry\("(\w+)", "(\w+)", R\.', source))
        self.assertEqual({"gallery", "music", "files"}, set(places.values()))
        # A notification's tap leads to what it tells of (the user,
        # 2026-12-24): a place the activity knows, and the screen shows.
        listed = re.search(r"NOTICE_PLACES = listOf\((.*?)\)", source)
        assert listed is not None
        known = set(re.findall(r'"(\w+)"', listed[1]))
        asked = {
            place
            for service in ANDROID.glob("src/**/*Service.kt")
            for place in re.findall(r'Notices\.tap\(context, "(\w+)"\)',
                                    service.read_text(encoding="utf-8"))
        }
        self.assertEqual({"downloads", "conversions", "player"}, asked)
        self.assertEqual(known, asked)
        screen = (ANDROID.parent / "qml/ui/app/UiMain.qml").read_text(
            encoding="utf-8")
        for place in known:
            self.assertIn(f'place === "{place}"', screen)
        self.assertLessEqual(set(places), set(aliases()))


if __name__ == "__main__":
    unittest.main()
