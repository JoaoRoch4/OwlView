"""What the build skills learned, read from their SKILL.md at run time, so
the server never drifts from them: the skills themselves, and their tables
of known failures matched against a log or a description."""

from __future__ import annotations

import re
from dataclasses import dataclass
from pathlib import Path

from .repo import ROOT

SKILLS = ROOT / ".claude" / "skills"
BUILD_SKILLS = ("cloud-builds", "cloud-tests", "build-optimization",
                "pc-build")

# A table's first header cell that makes it a table of known failures.
TABLE_HEADS = ("symptom", "mistake")

CODE = re.compile(r"`([^`]+)`")
WORD = re.compile(r"[a-z][a-z0-9_]{4,}")
PIPE = re.compile(r"(?<!\\)\|")
STOP = frozenset("""about after again before being cause every first found
from their there these thing those under until where which while would
whole needs never other""".split())


@dataclass(frozen=True)
class KnownIssue:
    """One row of a skill's table: what is seen, why, and what to do."""

    skill: str
    symptom: str
    cause: str
    fix: str

    def patterns(self) -> list[list[str]]:
        """The symptom's code spans, the text a log shows, lowercased; a
        span with an ellipsis is several pieces that must all appear."""
        found: list[list[str]] = []
        for span in CODE.findall(self.symptom):
            pieces = [piece.strip().lower()
                      for piece in re.split(r"…|\.\.\.", span)]
            pieces = [piece for piece in pieces if len(piece) >= 4]
            if pieces:
                found.append(pieces)
        return found

    def words(self) -> set[str]:
        """The symptom's and the cause's significant words."""
        text = f"{self.symptom} {self.cause}".lower()
        return {word for word in WORD.findall(text) if word not in STOP}


@dataclass(frozen=True)
class Match:
    """A known issue that fits a text, with how well."""

    issue: KnownIssue
    score: int
    evidence: list[str]

    @property
    def strength(self) -> str:
        """"log text" when a code span of the symptom is in the text;
        "words only" when only shared words matched (a lead, not a
        diagnosis)."""
        return "log text" if self.score >= 10 else "words only"


def skill_names() -> list[str]:
    """The build skills present in this checkout."""
    return [name for name in BUILD_SKILLS
            if (SKILLS / name / "SKILL.md").exists()]


def skill_text(name: str) -> str:
    """A build skill's SKILL.md."""
    if name not in BUILD_SKILLS:
        raise KeyError(f"not a build skill: {name} "
                       f"(one of {', '.join(BUILD_SKILLS)})")
    return (SKILLS / name / "SKILL.md").read_text(encoding="utf-8")


def cells(line: str) -> list[str]:
    """A Markdown table row's cells; `\\|` inside a cell stays a pipe."""
    inner = line.strip().removeprefix("|").removesuffix("|")
    return [cell.strip().replace("\\|", "|") for cell in PIPE.split(inner)]


def parse_tables(skill: str, text: str) -> list[KnownIssue]:
    """Every known-failure table's rows in a skill's text."""
    issues: list[KnownIssue] = []
    lines = text.splitlines()
    i = 0
    while i < len(lines):
        line = lines[i]
        if not line.lstrip().startswith("|"):
            i += 1
            continue
        head = cells(line)
        table = head[0].lower().startswith(TABLE_HEADS) and len(head) >= 3
        i += 2  # The header and its --- row.
        while i < len(lines) and lines[i].lstrip().startswith("|"):
            row = cells(lines[i])
            if table and len(row) >= 3:
                issues.append(KnownIssue(skill, row[0], row[1], row[2]))
            i += 1
    return issues


def known_issues(root: Path = SKILLS) -> list[KnownIssue]:
    """The known failures of every build skill."""
    issues: list[KnownIssue] = []
    for name in BUILD_SKILLS:
        path = root / name / "SKILL.md"
        if path.exists():
            issues += parse_tables(name, path.read_text(encoding="utf-8"))
    return issues


def diagnose(text: str, issues: list[KnownIssue] | None = None,
             limit: int = 5) -> list[Match]:
    """The known issues that fit text (a log excerpt, an annotation, or a
    description in words), best first. A code span of the symptom found
    in the text weighs most; otherwise three shared words are needed."""
    if issues is None:
        issues = known_issues()
    lowered = text.lower()
    words = {word for word in WORD.findall(lowered) if word not in STOP}
    matches: list[Match] = []
    for issue in issues:
        evidence: list[str] = []
        score = 0
        for pieces in issue.patterns():
            if all(piece in lowered for piece in pieces):
                score += 10
                evidence.append(" … ".join(pieces))
        shared = sorted(issue.words() & words)
        if score or len(shared) >= 3:
            score += len(shared)
            evidence += shared[:6]
            matches.append(Match(issue, score, evidence))
    matches.sort(key=lambda match: match.score, reverse=True)
    return matches[:limit]
