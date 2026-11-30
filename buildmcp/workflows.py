"""The GitHub workflows as their files say, read at run time: what a push
starts, and which runs share a concurrency group (a new one cancels the
older)."""

from __future__ import annotations

import functools
import re
from dataclasses import dataclass, field
from pathlib import Path
from typing import Any, cast

import yaml

from .repo import ROOT

WORKFLOWS = ROOT / ".github" / "workflows"

EXPR = re.compile(r"\$\{\{(.*?)\}\}")
DEFAULT = re.compile(r"\|\|\s*'([^']*)'")


@dataclass(frozen=True)
class Workflow:
    """One workflow file's triggers and concurrency."""

    file: str
    name: str
    push_branches: list[str] | None  # None: no push trigger at all.
    push_paths: list[str] | None  # None: any path.
    inputs: dict[str, Any] = field(default_factory=lambda: {})
    group: str | None = None

    def group_for(self, branch: str, variant: str = "release") -> str | None:
        """The concurrency group of a run on branch: `github.ref` and a
        `x || 'default'` expression filled in, as GitHub does."""
        if self.group is None:
            return None

        def fill(match: re.Match[str]) -> str:
            expression = match.group(1).strip()
            if expression == "github.ref":
                return f"refs/heads/{branch}"
            if "inputs.variant" in expression:
                return variant
            default = DEFAULT.search(expression)
            return default.group(1) if default else ""

        return EXPR.sub(fill, self.group)

    def pushed_by(self, branch: str, files: list[str]) -> list[str]:
        """The files of a push to branch that start this workflow (empty:
        it doesn't start)."""
        if self.push_branches is None:
            return []
        if self.push_branches and not any(glob_match(pattern, branch)
                                          for pattern in self.push_branches):
            return []
        if self.push_paths is None:
            return files
        return [path for path in files
                if any(glob_match(pattern, path)
                       for pattern in self.push_paths)]


@functools.cache
def glob_regex(pattern: str) -> re.Pattern[str]:
    """GitHub's filter pattern as a regex: `**` crosses folders, `*` and
    `?` don't."""
    out = ""
    i = 0
    while i < len(pattern):
        if pattern.startswith("**", i):
            out += ".*"
            i += 2
        elif pattern[i] == "*":
            out += "[^/]*"
            i += 1
        elif pattern[i] == "?":
            out += "[^/]"
            i += 1
        else:
            out += re.escape(pattern[i])
            i += 1
    return re.compile(out)


def glob_match(pattern: str, path: str) -> bool:
    """True when path matches a workflow's branch or path filter."""
    return glob_regex(pattern).fullmatch(path) is not None


def as_strings(value: object) -> list[str] | None:
    """A filter's list (a single string is a list of one)."""
    if value is None:
        return None
    if isinstance(value, str):
        return [value]
    return [str(item) for item in cast(list[object], value)]


def parse(path: Path) -> Workflow:
    """One workflow file."""
    data = cast(dict[Any, Any], yaml.safe_load(path.read_text("utf-8")))
    # YAML 1.1 reads the bare key `on` as True.
    raw: object = data.get("on", data.get(True)) or {}
    if isinstance(raw, (str, list)):
        raw = {name: None for name in as_strings(cast(object, raw)) or []}
    triggers = cast(dict[str, Any], raw)
    branches: list[str] | None = None
    paths: list[str] | None = None
    if "push" in triggers:
        push = cast(dict[str, Any], triggers["push"] or {})
        branches = as_strings(push.get("branches")) or []
        paths = as_strings(push.get("paths"))
    dispatch = cast(dict[str, Any], triggers.get("workflow_dispatch") or {})
    inputs = cast(dict[str, Any], dispatch.get("inputs") or {})
    concurrency = data.get("concurrency")
    group = None
    if isinstance(concurrency, dict):
        group = str(cast(dict[str, Any], concurrency).get("group"))
    elif isinstance(concurrency, str):
        group = concurrency
    return Workflow(path.name, str(data.get("name", path.stem)), branches,
                    paths, inputs, group)


def load(folder: Path = WORKFLOWS) -> list[Workflow]:
    """Every workflow of the repository."""
    return [parse(path) for path in sorted(folder.glob("*.yml"))]


def by_file(file: str, folder: Path = WORKFLOWS) -> Workflow:
    """One workflow by its file name (`build-apk` or `build-apk.yml`)."""
    name = file if file.endswith(".yml") else f"{file}.yml"
    path = folder / name
    if not path.exists():
        known = ", ".join(w.file for w in load(folder))
        raise KeyError(f"no workflow {name} (there are: {known})")
    return parse(path)


def variant_of_title(title: str) -> str:
    """The variant a run's title names ("Build APK (debug)"); a release
    run keeps the commit's message as its title."""
    match = re.search(r"\((debug|relDbg|max|release)\)\s*$", title)
    return match.group(1) if match else "release"
