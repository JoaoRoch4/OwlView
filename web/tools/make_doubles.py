#!/usr/bin/env python3
# SPDX-License-Identifier: BSD-3-Clause
"""The shell's doubles: C++ types with the app's names, and nothing behind.

The page (web/) shows the app's real QML. That QML uses some 180 C++ types;
the ones that only draw or lay out are the app's own, compiled as they are.
The rest (the player, the lists, the downloads, Android) become doubles: the
same class, properties, functions, signals and enums, read from the app's
headers by Qt's moc, whose values and answers come from TypeScript
(web/ts/app). A header that changes changes its double at the next configure.

    make_doubles.py --moc <moc> --src <src/> --out <dir> --real <name>...
                    [-I <dir>]...

--real names the headers (without .h) compiled as they are.
"""

from __future__ import annotations

import argparse
import json
import re
import subprocess
import sys
import tempfile
from dataclasses import dataclass, field
from pathlib import Path
from typing import Any

REGISTERED = re.compile(r"^\s*QML_(ELEMENT|VALUE_TYPE|NAMED_ELEMENT)\b", re.M)
ROLE = re.compile(r"\{\s*\w+,\s*\"(\w+)\"\s*\}")
POINTER = re.compile(r"^(.*\S)\s*\*$")

# The Qt bases a double keeps, and the shell's class that stands for each
# (web/src/double.h).
BASES = {
    "QObject": "owl::shell::ObjectDouble",
    "QAbstractListModel": "owl::shell::ModelDouble",
    "QSortFilterProxyModel": "owl::shell::ProxyDouble",
    "QQuickItem": "owl::shell::ItemDouble",
    "owl::presentation::ui::Tabs": "owl::shell::TabsDouble",
    "owl::presentation::ui::Info": "owl::shell::InfoDouble",
}
BASES |= {name.rpartition("::")[2]: base for name, base in BASES.items()}

# What a pointer to one of the app's own classes gets, when that class can't
# be made by itself (web/src/bases.h).
STANDS = {"owl::presentation::ui::ViewModes": "owl::shell::ViewsDouble"}

Json = dict[str, Any]


@dataclass
class Type:
    """One class of the app's, as moc reads it."""

    header: Path
    json: Json
    roles: list[str] = field(default_factory=list[str])

    @property
    def name(self) -> str:
        return self.json["className"]

    @property
    def full(self) -> str:
        return self.json["qualifiedClassName"]

    @property
    def space(self) -> str:
        return self.full.rpartition("::")[0]

    @property
    def info(self) -> dict[str, str]:
        return {i["name"]: i["value"] for i in self.json.get("classInfos", [])}

    @property
    def gadget(self) -> bool:
        return bool(self.json.get("gadget"))

    @property
    def base(self) -> str:
        parents = self.json.get("superClasses", [])
        return parents[0]["name"] if parents else ""

    def items(self, *kinds: str) -> list[Json]:
        return [i for kind in kinds for i in self.json.get(kind, [])]


def read(moc: Path, header: Path, includes: list[Path]) -> list[Type]:
    """The header's registered types."""
    with tempfile.TemporaryDirectory() as made:
        out = Path(made) / "moc.cpp"
        command = [str(moc), "--output-json", "-o", str(out), str(header)]
        command += [f"-I{path}" for path in includes]
        run = subprocess.run(command, capture_output=True, text=True, check=False)
        if run.returncode:
            sys.exit(f"moc can't read {header}:\n{run.stderr}")
        found = Path(f"{out}.json")
        if not found.exists():
            return []
        classes = json.loads(found.read_text())["classes"]
    source = header.with_suffix(".cpp")
    roles: list[str] = []
    if source.exists():
        body = re.search(
            r"::roleNames\(\) const \{(.*?)^\}", source.read_text(), re.S | re.M
        )
        if body:
            roles = ROLE.findall(body[1])
            roles += re.findall(r"insert\(\w+, \"(\w+)\"\)", body[1])
    return [Type(header, one, roles) for one in classes]


def enum_text(one: Type, name: str) -> str:
    """The enum as the header writes it: its values can be set by hand."""
    text = one.header.read_text()
    start = re.search(rf"^(?:class|struct)\s+{one.name}\b[^;]*?\{{", text, re.M)
    found = re.search(
        rf"\benum\s+(?:class\s+)?{name}\b[^;{{]*\{{.*?\}};",
        text[start.start() if start else 0 :],
        re.S,
    )
    if not found:
        sys.exit(f"{one.header}: enum {name} not found")
    # A value taken from a library's enum: nothing here needs that one.
    return re.sub(r" = static_cast<int>\([^)]*\)", "", found[0])


def parameter(kind: str) -> str:
    simple = kind in {"int", "bool", "double", "qreal", "qint64"}
    return kind if simple or kind.endswith("*") else f"const {kind}&"


class Writer:
    """The header and the source, one class after another."""

    def __init__(self, doubles: list[Type], real: list[Type]) -> None:
        self.real = real
        self.doubles = {one.full: one for one in doubles}
        self.header: list[str] = []
        self.source: list[str] = []

    def base_of(self, one: Type) -> str:
        return self.full_base(one) or BASES.get(one.base, one.base)

    def full_base(self, one: Type) -> str:
        """The base when it is a double too, by its full name."""
        for name in (one.base, f"{one.space}::{one.base}"):
            if name in self.doubles:
                return name
        return ""

    def ordered(self) -> list[Type]:
        """Value types first, then each class after its base."""
        done: dict[str, Type] = {}

        def add(one: Type) -> None:
            if one.full in done:
                return
            base = self.full_base(one)
            if base:
                add(self.doubles[base])
            if one.gadget:
                for prop in one.items("properties"):
                    for other in self.doubles.values():
                        if other.gadget and other is not one:
                            if re.search(rf"\b{other.name}\b", prop["type"]):
                                add(other)
            done[one.full] = one

        for one in sorted(self.doubles.values(), key=lambda t: not t.gadget):
            add(one)
        return list(done.values())

    # Value types.

    def value_type(self, one: Type) -> None:
        info = one.info
        lines = [f"struct {one.name} {{", "  Q_GADGET"]
        lines.append(f"  QML_VALUE_TYPE({info['QML.Element']})")
        if info.get("QML.CreationMethod") == "structured":
            lines.append("  QML_STRUCTURED_VALUE")
        props = one.items("properties")
        lines += [
            f"  Q_PROPERTY({p['type']} {p['name']} MEMBER {p['name']} FINAL)"
            for p in props
        ]
        lines.append(" public:")
        lines += [f"  {p['type']} {p['name']}{{}};" for p in props]
        lines.append(
            f"  friend bool operator==(const {one.name}&, const {one.name}&)"
            " = default;"
        )
        lines.append("};")
        self.in_space(self.header, one.space, lines)
        self.fill(one, {p["name"]: p["name"] for p in props})

    def fill(self, one: Type, members: dict[str, str]) -> None:
        """How a value type is read from TypeScript's object."""
        self.header.append(
            f"namespace owl::shell {{ template <> void read(const QJsonObject& from, "
            f"{one.full}& to); }}"
        )
        self.source.append(
            "template <> void owl::shell::read(const QJsonObject& from,"
            f" {one.full}& to) {{"
        )
        for name, member in members.items():
            self.source.append(
                f'  if (from.contains(QLatin1StringView("{name}"))) to.{member} ='
                f' fromJson<decltype(to.{member})>(from["{name}"]);'
            )
        self.source.append("}")

    # Objects.

    def object(self, one: Type) -> None:
        info = one.info
        base = self.base_of(one)
        shell_base = base.startswith("owl::shell::") or bool(self.full_base(one))
        lines = [f"class {one.name} : public {base}"]
        if not shell_base:
            lines[0] += ", public owl::shell::Double"
        lines[0] += " {"
        lines.append("  Q_OBJECT")
        if "QML.Element" in info or one.base == "QSortFilterProxyModel":
            lines.append("  QML_ELEMENT")
        if info.get("QML.Singleton") == "true":
            lines.append("  QML_SINGLETON")
        if info.get("QML.Creatable") == "false":
            lines.append('  QML_UNCREATABLE("the app makes it")')
        props = one.items("properties")
        for p in props:
            open_to_qml = p.get("write") or (p.get("member") and not p["constant"])
            end = f"WRITE put_{p['name']} " if open_to_qml else ""
            end += f"NOTIFY {p['notify']}" if p.get("notify") else ""
            lines.append(
                f"  Q_PROPERTY({p['type']} {p['name']} READ p_{p['name']}"
                f" {end or 'CONSTANT'} FINAL)"
            )
        lines.append(" public:")
        for one_enum in one.items("enums"):
            lines.append(enum_text(one, one_enum["name"]))
            lines.append(f"  Q_ENUM({one_enum['name']})")
        lines.append(f"  explicit {one.name}(QObject* parent = nullptr);")
        self.properties(one, props, lines)
        self.functions(one, lines)
        signals = one.items("signals")
        lines += [
            "  bool take(const QString& name, const QJsonValue& value) override;",
            "  bool tell(const QString& name, const QJsonArray& with) override;",
        ]
        if one.roles:
            lines.append("  QHash<int, QByteArray> roleNames() const override;")
        if signals:
            lines.append(" signals:")
            lines += [f"  void {s['name']}({self.arguments(s)});" for s in signals]
        lines.append(" protected:")
        lines.append(f"  {one.name}(QObject* parent, owl::shell::Quiet quiet);")
        lines.append(" private:")
        lines += [f"  {p['type']} v_{p['name']}{{}};" for p in props]
        lines.append("};")
        self.in_space(self.header, one.space, lines)
        self.made(one, base, shell_base)
        self.take(one, base, shell_base, props)
        self.tell(one, base, shell_base, signals)
        if one.roles:
            self.source += [
                f"QHash<int, QByteArray> {one.full}::roleNames() const {{",
                "  return withRoles({"
                + ", ".join(f'"{role}"' for role in one.roles)
                + "});",
                "}",
            ]

    def child(self, one: Type, kind: str) -> str:
        """The double a pointer names, when the shell can make it; else ''."""
        found = POINTER.match(kind)
        if not found:
            return ""
        for name in (found[1], f"{one.space}::{found[1]}"):
            if name in self.doubles:
                return name
            if name in STANDS:
                return STANDS[name]
        return ""

    def properties(self, one: Type, props: list[Json], lines: list[str]) -> None:
        for p in props:
            name, kind = p["name"], p["type"]
            lines.append(f"  {kind} p_{name}() const;")
            lines.append(f"  void put_{name}({parameter(kind)} value);")
            self.source.append(f"{self.outside(one, kind)} {one.full}::p_{name}() const {{")
            child = self.child(one, kind)
            if name == "count" and one.roles and kind == "int":
                self.source.append("  return rowCount();")
            elif child and not p.get("write"):
                # Made at the first look, unless TypeScript named another.
                lines.append(f"  bool set_{name} = false;")
                self.source.append(
                    f"  if (!v_{name} && !set_{name}) const_cast<{one.name}*>(this)->v_{name} ="
                    f" owl::shell::child<{child}>("
                    f'const_cast<{one.name}*>(this), "{name}");'
                )
                self.source.append(f"  return v_{name};")
            else:
                self.source.append(f"  return v_{name};")
            self.source.append("}")
            self.source += [
                f"void {one.full}::put_{name}({parameter(kind)} value) {{",
                f"  if (v_{name} == value) return;",
                f"  v_{name} = value;",
                f'  wrote("{name}", toJson(value));',
                f"  emit {p['notify']}();" if p.get("notify") else "",
                "}",
            ]

    def outside(self, one: Type, kind: str) -> str:
        """A type as it is written outside its class."""
        for one_enum in one.items("enums"):
            if kind == one_enum["name"]:
                return f"{one.full}::{kind}"
        return kind

    def arguments(self, function: Json) -> str:
        return ", ".join(
            f"{parameter(a['type'])} {a.get('name') or f'a{i}'}"
            for i, a in enumerate(function.get("arguments", []))
        )

    def functions(self, one: Type, lines: list[str]) -> None:
        seen: set[tuple[str, int]] = set()
        for m in one.items("methods", "slots"):
            count = len(m.get("arguments", []))
            if m["access"] != "public" or (m["name"], count) in seen:
                continue
            seen.add((m["name"], count))
            const = " const" if m.get("isConst") else ""
            lines.append(
                f"  Q_INVOKABLE {m['returnType']} {m['name']}"
                f"({self.arguments(m)}){const};"
            )
            given = ", ".join(
                f"toJson({a.get('name') or f'a{i}'})"
                for i, a in enumerate(m.get("arguments", []))
            )
            kind = m["returnType"]
            self.source.append(
                f"{self.outside(one, kind)} {one.full}::{m['name']}"
                f"({self.arguments(m)}){const} {{"
            )
            ask = f'ask("{m["name"]}", QJsonArray{{{given}}})'
            child = self.child(one, kind)
            if child:
                self.source.append(
                    f"  return owl::shell::pointed<{child}>("
                    f"const_cast<{one.name}*>(this), {ask});"
                )
            elif kind == "void":
                self.source.append(f"  {ask};")
            else:
                self.source.append(f"  return fromJson<{kind}>({ask});")
            self.source.append("}")

    def made(self, one: Type, base: str, shell_base: bool) -> None:
        up = f"{base}(parent, quiet)" if shell_base else f"{base}(parent)"
        self.source += [
            f"{one.full}::{one.name}(QObject* parent, owl::shell::Quiet quiet)",
            f"    : {up} {{ Q_UNUSED(quiet) }}",
            f"{one.full}::{one.name}(QObject* parent)",
            f"    : {one.name}(parent, owl::shell::Quiet{{}}) {{",
            f'  owl::shell::enroll(this, *this, "{one.name}");',
            "}",
        ]

    def take(
        self, one: Type, base: str, shell_base: bool, props: list[Json]
    ) -> None:
        self.source.append(
            f"bool {one.full}::take(const QString& name, const QJsonValue& value) {{"
        )
        for p in props:
            child = self.child(one, p["type"])
            if child and child not in STANDS.values():
                held = "" if p.get("write") else f" set_{p['name']} = true;"
                self.source.append(
                    f'  if (name == QLatin1StringView("{p["name"]}")) {{{held}'
                    f" put_{p['name']}(owl::shell::pointed<{child}>(this, value));"
                    " return true; }"
                )
                continue
            self.source.append(
                f'  if (name == QLatin1StringView("{p["name"]}")) {{'
                f" put_{p['name']}(fromJson<{self.outside(one, p['type'])}>(value));"
                " return true; }"
            )
        up = base if shell_base else "owl::shell::Double"
        self.source += [f"  return {up}::take(name, value);", "}"]

    def tell(
        self, one: Type, base: str, shell_base: bool, signals: list[Json]
    ) -> None:
        self.source.append(
            f"bool {one.full}::tell(const QString& name, const QJsonArray& with) {{"
        )
        for s in signals:
            given = ", ".join(
                f"fromJson<{self.outside(one, a['type'])}>(with.at({i}))"
                for i, a in enumerate(s.get("arguments", []))
            )
            self.source.append(
                f'  if (name == QLatin1StringView("{s["name"]}")) {{'
                f" emit {s['name']}({given}); return true; }}"
            )
        up = base if shell_base else "owl::shell::Double"
        self.source += [f"  return {up}::tell(name, with);", "}"]

    def in_space(self, to: list[str], space: str, lines: list[str]) -> None:
        to += [f"namespace {space} {{", *lines, f"}}  // namespace {space}"]

    def write(self, out: Path) -> None:
        ordered = self.ordered()
        self.header += [
            f"namespace {one.space} {{ class {one.name}; }}"
            for one in ordered
            if not one.gadget
        ]
        real_values = [one for one in self.real if one.gadget]
        for one in real_values:
            members = {
                p["name"]: p["member"]
                for p in one.items("properties")
                if p.get("member")
            }
            self.fill(one, members)
        for one in ordered:
            if one.gadget:
                self.value_type(one)
            else:
                self.object(one)
        # A list's row can hold a value type: {$type: "homeItem", …}.
        self.source.append(
            "QVariant owl::shell::valueNamed(const QString& type,"
            " const QJsonObject& from) {"
        )
        for one in [*real_values, *(t for t in ordered if t.gadget)]:
            self.source.append(
                f'  if (type == QLatin1StringView("{one.info["QML.Element"]}"))'
                f" return QVariant::fromValue(fromJson<{one.full}>(from));"
            )
        self.source += ["  return {};", "}"]
        real_headers = sorted({one.header.name for one in self.real})
        top = "// Made by web/tools/make_doubles.py: don't edit.\n"
        write(
            out / "doubles.h",
            top
            + "#ifndef DOUBLES_H\n#define DOUBLES_H\n"
            + "#include <qqmlregistration.h>\n"
            + "".join(f'#include "{name}"\n' for name in real_headers)
            + '#include "bases.h"\n#include "double.h"\n#include "mediaplayer.h"\n'
            + "\n".join(self.header)
            + "\n#endif\n",
        )
        write(
            out / "doubles.cpp",
            top + '#include "doubles.h"\nusing namespace owl::shell;\n'
            + "\n".join(self.source)
            + "\n",
        )


def write(path: Path, text: str) -> None:
    """Only when it changed: what includes it is then left alone."""
    if not path.exists() or path.read_text() != text:
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text)


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__.partition("\n")[0])
    parser.add_argument("--moc", type=Path, required=True)
    parser.add_argument("--src", type=Path, required=True)
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument("--real", nargs="+", required=True)
    parser.add_argument("-I", dest="includes", action="append", type=Path, default=[])
    options = parser.parse_args()
    includes: list[Path] = list(options.includes)
    includes += sorted({h.parent for h in options.src.rglob("*.h")})
    doubles: list[Type] = []
    real: list[Type] = []
    names = set(options.real)
    for header in sorted(options.src.rglob("*.h")):
        if not REGISTERED.search(header.read_text()):
            continue
        found = [
            one
            for one in read(options.moc, header, includes)
            if one.json.get("gadget") or one.json.get("object")
        ]
        if header.stem in names:
            real += found
        else:
            doubles += [
                one
                for one in found
                if "QML.Element" in one.info or one.base == "QSortFilterProxyModel"
            ]
    Writer(doubles, real).write(options.out)
    print(f"doubles: {len(doubles)} of the app's types, {len(real)} compiled as they are")


if __name__ == "__main__":
    main()
