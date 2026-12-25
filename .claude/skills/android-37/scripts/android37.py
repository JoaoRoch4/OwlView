#!/usr/bin/env python3
# SPDX-License-Identifier: BSD-3-Clause
"""Android 37's documentation, read a page or a section at a time.

A page comes from a copy of the documentation on this machine, else from
developer.android.com, which serves every page as Markdown (kept in a cache).

  android37.py page Notification.Builder            a class, by its name
  android37.py page Notification.Builder -s setShortCriticalText
  android37.py page about/versions/17/features      a page, by its address
  android37.py perm POST_NOTIFICATIONS CAMERA       permissions, by name
  android37.py search 'while-in-use' -d develop     needs the copy
  android37.py fetch                                gets the copy (290 MB)
  android37.py where                                what is being read
"""

from __future__ import annotations

import argparse
import os
import re
import shutil
import subprocess
import sys
import tarfile
import tempfile
import urllib.error
import urllib.request
from collections.abc import Iterator
from pathlib import Path
from typing import NamedTuple

SITE = "https://developer.android.com"
PERMISSIONS = "reference/android/Manifest.permission"
# A page longer than this shows its headings instead, to be read by section.
WHOLE_PAGE = 20_000
# The copy: the user's private repository.
REPOSITORY = "JoaoRoch4/claude-storage"
PACK = "tmp/2026-12-25-android37-docs.tar.gz"
FOLDER = "android37-docs"


class Stop(Exception):
    """Ends the program with a message."""


# --- Where the pages are ---------------------------------------------------


def copy_places() -> list[Path]:
    named = os.environ.get("ANDROID37_DOCS")
    home = Path.home()
    return [
        *([Path(named).expanduser()] if named else []),
        home / FOLDER,
        home / "projects" / FOLDER,
        home / ".local" / "share" / FOLDER,
    ]


def local_copy() -> Path | None:
    for place in copy_places():
        if (place / f"{PERMISSIONS}.md").is_file():
            return place
    return None


def cache() -> Path:
    base = os.environ.get("XDG_CACHE_HOME")
    return (Path(base) if base else Path.home() / ".cache") / FOLDER


def read_page(path: str) -> str:
    """The page's Markdown, as the site gives it."""
    if re.search(r"(^|/)\.\.(/|$)", path):
        raise Stop(f"not a page: {path}")
    copy = local_copy()
    places = [*([copy] if copy else []), cache()]
    for place in places:
        file = place / f"{path}.md"
        if file.is_file():
            return file.read_text(encoding="utf-8", errors="replace")
    url = f"{SITE}/{path}.md.txt"
    request = urllib.request.Request(url, headers={"User-Agent": "android37-docs"})
    try:
        with urllib.request.urlopen(request, timeout=40) as reply:
            text = reply.read().decode("utf-8", errors="replace")
    except urllib.error.HTTPError as error:
        raise Stop(f"{url}: HTTP {error.code}; no such page in Markdown") from error
    except OSError as error:
        raise Stop(f"{url}: {error}") from error
    kept = cache() / f"{path}.md"
    kept.parent.mkdir(parents=True, exist_ok=True)
    kept.write_text(text, encoding="utf-8")
    return text


def resolve(name: str) -> str:
    """The address of a page, from an address, a link or a class's name."""
    path = re.sub(r"^https?://developer\.android\.com/", "", name.strip())
    path = re.sub(r"[?#].*$", "", path).strip("/")
    path = re.sub(r"(\.md\.txt|\.md|\.html)$", "", path)
    if "/" in path:
        return path
    # android.app.Notification.Builder: the package is what is in lower case.
    full = re.match(r"^((?:[a-z][a-z0-9_]*\.)+)([A-Z].*)$", path)
    if full:
        return f"reference/{full[1].replace('.', '/')}{full[2]}"
    index = read_page("reference/classes")
    link = r"^\| \[({})\]\(https://developer\.android\.com/(reference/\S+?)\.md\.txt\)"
    found = re.findall(link.format(re.escape(path)), index, re.M | re.I)
    exact = [page for shown, page in found if shown == path]
    pages = exact or [page for _, page in found]
    if len(pages) == 1:
        return pages[0]
    if pages:
        raise Stop(f"{path} is more than one class:\n  " + "\n  ".join(pages))
    near = re.findall(link.format(rf"[^\]]*{re.escape(path)}[^\]]*"), index, re.M | re.I)
    hint = "\n  ".join(page for _, page in near[:15])
    raise Stop(f"no class {path}" + (f"; these have it in the name:\n  {hint}" if hint else ""))


# --- What a page says ------------------------------------------------------


def tidy(text: str) -> str:
    """Without the links' addresses, the pictures and the empty lines."""
    address = r"\((?:[^()\s]|\([^()]*\))*(?:\s+\"[^\"]*\")?\)"
    text = re.sub(rf"!\[[^\]]*\]{address}", "", text)
    text = re.sub(rf"\[((?:[^\[\]]|\[[^\[\]]*\])*)\]{address}", r"\1", text)
    text = re.sub(r"^> Documentation index:.*$", "", text, flags=re.M)
    text = re.sub(r"^<br />$", "", text, flags=re.M)
    return re.sub(r"\n{3,}", "\n\n", text).strip()


class Heading(NamedTuple):
    line: int
    level: int
    title: str


def headings(lines: list[str]) -> list[Heading]:
    found: list[Heading] = []
    fenced = False
    for number, line in enumerate(lines):
        if line.lstrip().startswith("```"):
            fenced = not fenced
        match = None if fenced else re.match(r"^(#{1,6})\s+(.+?)\s*$", line)
        if match:
            found.append(Heading(number, len(match[1]), match[2]))
    return found


def sections(text: str, wanted: str) -> list[str]:
    """Each section whose heading is wanted, else has it, with what is under it."""
    lines = text.splitlines()
    every = headings(lines)
    same = [h for h in every if h.title.strip("`").lower() == wanted.lower()]
    chosen = same or [h for h in every if wanted.lower() in h.title.lower()]
    found: list[str] = []
    end = -1
    for heading in chosen:
        if heading.line < end:
            continue  # Inside the one before.
        after = (h.line for h in every if h.line > heading.line and h.level <= heading.level)
        end = next(after, len(lines))
        found.append("\n".join(lines[heading.line : end]).strip())
    return found


def outline(text: str) -> str:
    shown: list[str] = []
    for heading in headings(text.splitlines()):
        line = "  " * (heading.level - 1) + heading.title
        if not shown or shown[-1] != line:  # An overload has the same name.
            shown.append(line)
    return "\n".join(shown)


class Permission(NamedTuple):
    name: str
    level: str
    """Its protection level, as the page writes it; empty when it doesn't."""
    since: str
    deprecated: bool
    text: str

    @property
    def kind(self) -> str:
        """How an app gets it."""
        parts = set(re.split(r"\W+", self.level))
        if "dangerous" in parts:
            return "runtime"
        if "normal" in parts:
            return "install"
        if parts & {"appop", "appops"}:
            return "special"
        return "system" if self.level else "unknown"


def permissions() -> Iterator[Permission]:
    page = tidy(read_page(PERMISSIONS))
    for body in re.split(r"^### ", page.split("## Constants", 1)[-1], flags=re.M)[1:]:
        name = body.split("\n", 1)[0].strip()
        if f"String {name}" not in body:
            continue
        level = re.search(r"Protection level: *([a-z0-9A-Z|\\]+)", body)
        since = re.search(r"^Added in (?:API level|version) ([\d.]+)", body, re.M)
        text = re.sub(r"^```.*?^```$", "", body, flags=re.M | re.S)
        text = re.sub(r"\b(Added|Deprecated) in\s+(API\s+level|version)\s+[\d.]+[ \t]*$", "", text, flags=re.M)
        text = re.sub(r"^(Constant Value:|\".*\")$", "", text, flags=re.M)
        text = re.sub(r"\n{3,}", "\n\n", text.split("\n", 1)[-1]).strip()
        yield Permission(
            name,
            level[1].replace("\\", "").strip("|") if level else "",
            since[1] if since else "?",
            "This constant was deprecated" in body,
            text,
        )


# --- The commands ----------------------------------------------------------


def show_page(name: str, section: str | None, everything: bool) -> str:
    path = resolve(name)
    text = tidy(read_page(path))
    source = f"# {SITE}/{path}\n"
    if section:
        found = sections(text, section)
        if not found:
            raise Stop(f"no section with {section!r}; the page has:\n{outline(text)}")
        return source + "\n" + "\n\n".join(found)
    if everything or len(text) <= WHOLE_PAGE:
        return source + "\n" + text
    return (
        f"{source}{len(text) // 1000}k characters: its headings. "
        "One of them: -s NAME; the whole page: -a.\n\n" + outline(text)
    )


KINDS = {
    "runtime": "runtime: declare it and ask with the system's dialog",
    "install": "normal: declaring it is enough (with an appop, it can still be taken back)",
    "special": "special access: declare it, and the user grants it in Settings, if any app may have it",
    "system": "for the system, a role or the same signature: an app doesn't get it",
    "unknown": "the page doesn't say its protection level",
}


def show_permissions(names: list[str]) -> str:
    known = list(permissions())
    shown: list[str] = []
    for name in names:
        wanted = name.rsplit(".", 1)[-1].upper()
        found = [p for p in known if p.name == wanted]
        if not found:
            near = [p.name for p in known if wanted in p.name]
            shown.append(f"{wanted}: not in the page" + (f"; near: {', '.join(near)}" if near else ""))
        for one in found:
            old = ", DEPRECATED" if one.deprecated else ""
            shown.append(
                f"## {one.name} (since API {one.since}{old})\n"
                f"{KINDS[one.kind]} [{one.level or 'no level'}]\n\n{one.text}"
            )
    return "\n\n".join(shown)


def search(pattern: str, folder: str, most: int) -> str:
    copy = local_copy()
    if not copy:
        raise Stop("searching needs the copy on this machine: android37.py fetch")
    wanted = re.compile(pattern, re.I)
    shown: list[str] = []
    files = 0
    for file in sorted((copy / folder).rglob("*.md")):
        text = file.read_text(encoding="utf-8", errors="replace")
        if not wanted.search(text):
            continue
        files += 1
        for number, line in enumerate(text.splitlines(), 1):
            if len(shown) < most and wanted.search(line):
                page = file.relative_to(copy).with_suffix("").as_posix()
                shown.append(f"{page}:{number}: {tidy(line)[:220]}")
    if not files:
        return f"nothing for {pattern!r} in {folder or 'the copy'}"
    more = f"\n… the first {most}: narrow it with -d, or raise -n" if len(shown) == most else ""
    return "\n".join(shown) + f"\n{files} pages{more}"


def download(to: Path) -> None:
    """The pack, by gh, else with the token in GH_TOKEN."""
    address = f"repos/{REPOSITORY}/contents/{PACK}"
    raw = "Accept: application/vnd.github.raw"
    if shutil.which("gh"):
        with to.open("wb") as out:
            done = subprocess.run(["gh", "api", address, "-H", raw], stdout=out, check=False)
        if done.returncode == 0:
            return
        raise Stop(f"gh couldn't download {REPOSITORY}/{PACK} (is it logged in?)")
    token = os.environ.get("GH_TOKEN")
    if not token:
        raise Stop("the copy is in a private repository: log gh in, or set GH_TOKEN")
    request = urllib.request.Request(
        f"https://api.github.com/{address}",
        headers={"Accept": raw.split(": ")[1], "Authorization": f"Bearer {token}"},
    )
    with urllib.request.urlopen(request, timeout=300) as reply, to.open("wb") as out:
        shutil.copyfileobj(reply, out)


def fetch(where: str | None) -> str:
    place = Path(where).expanduser() if where else copy_places()[-1]
    if (place / f"{PERMISSIONS}.md").is_file():
        return f"already in {place}"
    if place.exists() and any(place.iterdir()):
        raise Stop(f"{place} exists and has something else in it")
    place.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=place.parent) as scratch:
        pack = Path(scratch) / "pack.tar.gz"
        download(pack)
        with tarfile.open(pack) as tar:
            tar.extractall(scratch, filter="data")
        if place.exists():
            place.rmdir()
        (Path(scratch) / FOLDER).rename(place)
    return f"in {place}" + ("" if local_copy() else f"; export ANDROID37_DOCS={place}")


def where() -> str:
    copy = local_copy()
    if copy:
        return f"the copy in {copy}"
    return f"{SITE}, kept in {cache()}; search needs the copy (fetch)"


def table(rows: list[Permission]) -> str:
    lines = ["| Permission | API | What for |", "|---|---|---|"]
    for one in rows:
        first = re.split(r"(?<=\.)\s", " ".join(one.text.split()), maxsplit=1)[0]
        first = re.sub(r"\s*Protection level:.*$", "", first).replace("|", "/").replace("**", "")
        if len(first) > 170:
            first = first[:167].rstrip() + "…"
        old = " (deprecated)" if one.deprecated else ""
        lines.append(f"| `{one.name}`{old} | {one.since} | {first} |")
    return "\n".join(lines)


def permissions_list() -> str:
    """references/permissions.md, made again from the page."""
    every = sorted(permissions(), key=lambda one: one.name)
    groups = {kind: [one for one in every if one.kind == kind] for kind in KINDS}
    parts = [
        f"# Android 37's permissions ({len(every)})\n\n"
        "Made by `scripts/android37.py permissions-list` from "
        f"{SITE}/{PERMISSIONS} (Android Open Source Project, Apache 2.0). "
        "One in full: `android37.py perm NAME`.\n\n"
        "- **New in 37, 37.1 and 37.2:** "
        + ", ".join(f"`{p.name}` ({p.since}, {p.kind})" for p in every if p.since.startswith("37"))
    ]
    titles = {
        "runtime": "Runtime: declare and ask (the system's dialog)",
        "special": "Special access: declare it, and the user grants it in Settings (some only the system gives)",
        "install": "Normal: declaring it is enough",
    }
    parts += [f"## {title} ({len(groups[kind])})\n\n{table(groups[kind])}" for kind, title in titles.items()]
    system = ", ".join(f"`{one.name}`" for one in groups["system"])
    unknown = ", ".join(f"`{one.name}`" for one in groups["unknown"])
    parts.append(f"## The system's: an app doesn't get them ({len(groups['system'])})\n\n{system}")
    parts.append(
        f"## No protection level in the page ({len(groups['unknown'])})\n\n"
        f"Mostly the system's too; `perm NAME` before counting on one.\n\n{unknown}"
    )
    return "\n\n".join(parts)


def arguments() -> argparse.Namespace:
    raw = argparse.RawDescriptionHelpFormatter
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=raw)
    commands = parser.add_subparsers(dest="command", required=True)
    page = commands.add_parser("page", help="a class or a page")
    page.add_argument("name")
    page.add_argument("-s", "--section", help="only the sections with this in the heading")
    page.add_argument("-a", "--all", action="store_true", help="the whole page, however long")
    perm = commands.add_parser("perm", help="permissions, by name")
    perm.add_argument("names", nargs="+")
    find = commands.add_parser("search", help="a regular expression in the copy")
    find.add_argument("pattern")
    find.add_argument("-d", "--dir", default="", help="only under this folder")
    find.add_argument("-n", "--most", type=int, default=40, help="lines (40)")
    get = commands.add_parser("fetch", help="download the copy")
    get.add_argument("place", nargs="?")
    commands.add_parser("where", help="what is being read")
    commands.add_parser("permissions-list", help="references/permissions.md, again")
    return parser.parse_args()


def main() -> int:
    args = arguments()
    try:
        match args.command:
            case "page":
                print(show_page(args.name, args.section, args.all))
            case "perm":
                print(show_permissions(args.names))
            case "search":
                print(search(args.pattern, args.dir, args.most))
            case "fetch":
                print(fetch(args.place))
            case "permissions-list":
                print(permissions_list())
            case _:
                print(where())
    except Stop as stop:
        print(f"android37: {stop}", file=sys.stderr)
        return 1
    except BrokenPipeError:
        os.dup2(os.open(os.devnull, os.O_WRONLY), sys.stdout.fileno())
    return 0


if __name__ == "__main__":
    sys.exit(main())
