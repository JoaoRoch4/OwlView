"""The CLAUDE.md's documentation rules, checked without a person reading:

- Doxygen gives no warning (its own log, from the last index);
- a path or pattern with `<…>` or `#` sits between backticks, or Doxygen
  reads it as an HTML tag or a link and drops it;
- never in the first sentence, which JAVADOC_AUTOBRIEF makes the brief;
- documentation comments are Javadoc (`/** */` above, `/**< */` beside),
  not `//` above a declaration in a header;
- and which public declarations have no documentation at all (from the
  XML: no second Doxygen run)."""

from __future__ import annotations

import re
from dataclasses import dataclass
from pathlib import Path

from .model import Index
from .repo import ROOT, tracked

JAVADOC = re.compile(r"/\*\*<?(.*?)\*/", re.S)
TICKS = re.compile(r"`[^`\n]*`")
CODE = re.compile(r"[\\@]code\b.*?[\\@]endcode\b", re.S)
TAG = re.compile(r"</?([A-Za-z][\w:-]*)[^<>\n]*>?")
HASH = re.compile(r"(?<![\w&`])#(\w+)")
# Doxygen's own HTML: these tags are meant.
HTML = {"a", "b", "i", "u", "s", "em", "strong", "code", "tt", "br", "p",
        "ul", "ol", "li", "pre", "sub", "sup", "small", "table", "tr", "td",
        "th", "kbd", "dl", "dt", "dd", "hr", "img", "span", "div", "var",
        "blockquote", "caption", "center", "del", "ins", "strike"}
# A declaration at class or namespace scope.
DECLARATION = re.compile(
    r"^(?:template\s*<.*>\s*)?(?:(?:static|virtual|inline|constexpr|"
    r"explicit|const|friend|struct|class|enum|using|typedef|Q_INVOKABLE|"
    r"Q_PROPERTY|Q_SIGNALS|[A-Za-z_][\w:<>,* &]*)\s*)+[\w~:<>]+\s*[({;=:]")
SCOPE = re.compile(r"\b(class|struct|namespace|enum|union)\b[^;()]*$")
TOOLS = ("NOLINT", "clang-format", "IWYU", "namespace", "NOLINTNEXTLINE")

CHECKS = ("doxygen", "html", "first-sentence", "line-comment",
          "undocumented")


@dataclass(frozen=True)
class Finding:
    """One broken rule."""

    check: str
    file: str
    line: int
    message: str

    def as_dict(self) -> dict[str, object]:
        """The finding for a tool's answer."""
        return {"check": self.check, "at": f"{self.file}:{self.line}",
                "message": self.message}


def comments(text: str) -> list[tuple[int, str]]:
    """Each Javadoc comment's first line and its text, without the
    leading stars."""
    out: list[tuple[int, str]] = []
    for match in JAVADOC.finditer(text):
        line = text.count("\n", 0, match.start()) + 1
        body = "\n".join(re.sub(r"^\s*\*?\s?", "", part)
                         for part in match.group(1).splitlines())
        out.append((line, body))
    return out


def outside_code(body: str) -> str:
    """body without its backtick spans and code blocks, each replaced by
    a placeholder of the same lines."""
    body = CODE.sub(lambda m: "\n" * m.group(0).count("\n"), body)
    return TICKS.sub("``", body)


def first_sentence(body: str) -> str:
    """What JAVADOC_AUTOBRIEF takes as the brief: up to the first period
    followed by white space, or the first blank line."""
    para = body.strip().split("\n\n", 1)[0]
    found = re.search(r"\.\s", para + " ")
    return para[:found.start() + 1] if found else para


def check_html(file: str, text: str) -> list[Finding]:
    """`<…>` and `#name` outside backticks in Javadoc comments."""
    out: list[Finding] = []
    for line, body in comments(text):
        plain = outside_code(body)
        for offset, part in enumerate(plain.splitlines()):
            for tag in TAG.finditer(part):
                if tag.group(1).lower() not in HTML:
                    out.append(Finding(
                        "html", file, line + offset,
                        f"{tag.group(0)!r} outside backticks: the CLAUDE.md "
                        "puts a pattern with <…> between backticks (Doxygen "
                        "reads a known tag as HTML)"))
            for name in HASH.finditer(part):
                out.append(Finding(
                    "html", file, line + offset,
                    f"'#{name.group(1)}' outside backticks: the CLAUDE.md "
                    "puts a pattern with # between backticks (Doxygen "
                    "reads #name as a link)"))
    return out


def check_first_sentence(file: str, text: str) -> list[Finding]:
    """A path or pattern with `<…>` or `#` in the brief (the CLAUDE.md's
    words; a plain path is allowed)."""
    out: list[Finding] = []
    for line, body in comments(text):
        brief = first_sentence(body)
        spans = TICKS.findall(brief)
        bad = [span for span in spans
               if any(mark in span for mark in "<#")]
        if bad:
            out.append(Finding(
                "first-sentence", file, line,
                f"the brief (first sentence) holds {', '.join(bad[:3])}: "
                "paths and patterns go after it"))
    return out


def check_line_comments(file: str, text: str) -> list[Finding]:
    """A `//` comment right above a declaration at class or namespace
    scope of a header (a comment inside a function body is fine)."""
    out: list[Finding] = []
    scopes: list[bool] = []  # True: class/namespace scope; False: a body.
    pending: tuple[int, str] | None = None
    opener = ""
    for number, raw in enumerate(text.splitlines(), 1):
        line = raw.strip()
        at_scope = not scopes or scopes[-1]
        if line.startswith("//") and not line.startswith(("///", "//!")):
            if pending is None and at_scope and not any(
                    tool in line for tool in TOOLS):
                pending = (number, line)
            continue
        if pending is not None and at_scope and line and \
                not line.startswith(("#", "}", "public", "private",
                                     "protected", "signals", "Q_SIGNALS",
                                     "/*", "static_assert")) and \
                DECLARATION.match(line):
            out.append(Finding(
                "line-comment", file, pending[0],
                f"`{pending[1][:60]}` above `{line[:50]}`: a declaration's "
                "comment is Javadoc (`/** */`)"))
        pending = None
        code = re.sub(r'"(?:\\.|[^"\\])*"|//.*$', "", line)
        opener = f"{opener} {code}" if "{" not in code and ";" not in code \
            else opener
        for char in code:
            if char == "{":
                scopes.append(bool(SCOPE.search(
                    f"{opener} {code.split('{', 1)[0]}")))
                opener = ""
            elif char == "}" and scopes:
                scopes.pop()
        if ";" in code:
            opener = ""
    return out


def check_undocumented(index: Index, files: set[str]) -> list[Finding]:
    """Public classes and members of headers with no documentation.
    Constructors, destructors, overrides (documented on the base) and
    inherited constructors are left out."""
    out: list[Finding] = []
    for compound in index.types():
        if compound.anonymous or compound.file not in files:
            continue
        if not compound.brief and not compound.detail:
            out.append(Finding("undocumented", compound.file, compound.line,
                               f"{compound.kind} {compound.name}"))
        bases = {base.rsplit("::", 1)[-1] for base in compound.bases}
        # A Q_PROPERTY's getter, setter and notify signal: the property
        # says what they are.
        accessors: set[str] = set()
        for member in compound.members:
            if member.kind == "property":
                name = member.name
                accessors |= {name, f"set{name[:1].upper()}{name[1:]}",
                              f"{name}Changed"}
        for member in compound.members:
            if member.documented or member.protection != "public" or \
                    member.file != compound.file:
                continue
            if member.name in bases or member.name in (
                    compound.short, f"~{compound.short}") or \
                    "override" in member.signature or \
                    member.name.startswith("operator") or \
                    (member.kind != "property" and member.name in accessors):
                continue
            out.append(Finding("undocumented", member.file, member.line,
                               f"{member.kind} {compound.name}::"
                               f"{member.name}"))
    return out


def sources(paths: list[str] | None) -> list[str]:
    """The C++ files Doxygen reads (src/, as the Doxyfile's INPUT), or the
    ones asked for (a folder takes everything under it)."""
    every = [name for name in tracked("src")
             if name.endswith((".h", ".hpp", ".cpp"))]
    if not paths:
        return every
    wanted = [path.rstrip("/") for path in paths]
    return [name for name in every
            if any(name == path or name.startswith(f"{path}/")
                   for path in wanted)]


def run(index: Index | None, doxygen_warnings: list[str],
        paths: list[str] | None = None,
        checks: list[str] | None = None) -> list[Finding]:
    """Every check asked for (all by default) over paths."""
    asked = set(checks or CHECKS)
    files = sources(paths)
    out: list[Finding] = []
    if "doxygen" in asked:
        for line in doxygen_warnings:
            found = re.match(r"([^:]+):(\d+): (.*)", line)
            if found and (not paths or found.group(1) in files):
                out.append(Finding("doxygen", found.group(1),
                                   int(found.group(2)), found.group(3)))
            elif not found and not paths:
                out.append(Finding("doxygen", "", 0, line))
    for name in files:
        text = (ROOT / name).read_text("utf-8", "replace")
        if "html" in asked:
            out.extend(check_html(name, text))
        if "first-sentence" in asked:
            out.extend(check_first_sentence(name, text))
        if "line-comment" in asked and name.endswith((".h", ".hpp")):
            out.extend(check_line_comments(name, text))
    if "undocumented" in asked and index is not None:
        headers = {name for name in files if name.endswith((".h", ".hpp"))}
        out.extend(check_undocumented(index, headers))
    return out


def file_text(path: Path) -> str:
    """A file's text, for the tests."""
    return path.read_text("utf-8")
