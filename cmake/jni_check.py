#!/usr/bin/env python3
# SPDX-License-Identifier: BSD-3-Clause
"""Every class and static method the C++ names is in the APK.

A JNI name is only a text to the C++ compiler and to R8 alike: one that is
misspelt, or that R8 dropped (android/proguard-rules.pro), fails when it is
called, on the phone. This reads the names out of src/ and looks for them in
the finished APK's classes, with the SDK's dexdump.

    jni_check.py <src folder> <apk or dex> [<dexdump>]
"""

from __future__ import annotations

import re
import subprocess
import sys
from pathlib import Path
from typing import NamedTuple

APP = "com/rocha/owlview/"
# Android's and Java's own classes aren't in the APK.
SYSTEM = ("android/", "java/", "javax/", "dalvik/")

COMMENT = re.compile(r'//[^\n]*|/\*.*?\*/|("(?:\\.|[^"\\\n])*")', re.S)
JOINED = re.compile(r'"\s*"')
APP_CLASS = re.compile(r'OWL_JNI_CLASS\(\s*"(\w+)"\s*\)')
CLASS = r'"((?:[a-z]\w*/)+[A-Z]\w*(?:\$\w+)*)"'
CONSTANT = re.compile(r"\bk\w+(?=\[\]\s*=\s*" + CLASS + ")")
STATIC_CALL = re.compile(
    r"callStatic(?:Object)?Method\s*(?:<[^>]*>)?\s*\(\s*"
    r'(?:(k\w+)|' + CLASS + r')\s*,\s*"(\w+)"(?:\s*,\s*"(\([^"]*)")?')
NATIVES = re.compile(r"registerNativeMethods\(\s*(k\w+)\s*,(.*?)\)\s*;", re.S)
NATIVE = re.compile(r'\{\s*"(\w+)"\s*,\s*"(\([^"]*)"')
CALL = re.compile(r'(?:"(\w+)"\s*,\s*)?"(\([^"]*\)[^"]*)"')
IN_SIGNATURE = re.compile(r"L([\w/$]+);")


class Name(NamedTuple):
    owner: str  # Empty: a method of an object, whichever its class.
    method: str = ""  # Empty: the class alone.
    signature: str = ""  # Empty: the C++ left it to QJniObject.

    def __str__(self) -> str:
        return self.owner + (f".{self.method}{self.signature}"
                             if self.method else "")


def names_in(text: str) -> set[Name]:
    """What one C++ file asks of the APK."""
    text = COMMENT.sub(lambda m: m[1] or " ", text)
    text = APP_CLASS.sub(lambda m: f'"{APP}{m[1]}"', text)
    text = JOINED.sub("", text)
    constants = {m[0]: m[1] for m in CONSTANT.finditer(text)}
    found = {Name(m[1]) for m in re.finditer(CLASS, text)}
    for constant, literal, method, signature in STATIC_CALL.findall(text):
        owner = literal or constants.get(constant, "")
        if owner:
            found.add(Name(owner, method, signature))
    for constant, body in NATIVES.findall(text):
        for method, signature in NATIVE.findall(body):
            if constant in constants:
                found.add(Name(constants[constant], method, signature))
    for method, signature in CALL.findall(text):
        owners = {owner for owner in IN_SIGNATURE.findall(signature)
                  if not owner.startswith(SYSTEM)}
        found |= {Name(owner) for owner in owners}
        if method and owners:
            found.add(Name("", method, signature))
    return {name for name in found if not name.owner.startswith(SYSTEM)}


def defined_in(dump: str) -> dict[str, set[tuple[str, str]]]:
    """dexdump's text: each class of the APK and its methods."""
    classes: dict[str, set[tuple[str, str]]] = {}
    methods: set[tuple[str, str]] = set()
    name = ""
    for line in dump.splitlines():
        key, colon, value = line.partition(":")
        if not colon:
            continue
        key, value = key.strip(), value.strip().strip("'")
        if key == "Class descriptor":
            methods = classes.setdefault(value[1:-1], set())
        elif key == "name":
            name = value
        elif key == "type" and value.startswith("("):
            methods.add((name, value))
    return classes


def missing(names: set[Name],
            classes: dict[str, set[tuple[str, str]]]) -> list[Name]:
    def there(name: Name) -> bool:
        methods = classes.get(name.owner)
        if methods is None or not name.method:
            return methods is not None
        if name.signature:
            return (name.method, name.signature) in methods
        return any(method == name.method for method, _ in methods)

    # A method of an object names no class in the C++: its signature does.
    anywhere = {method for methods in classes.values() for method in methods}
    lost = {name for name in names
            if not name.owner and name[1:] not in anywhere}
    names = {name for name in names if name.owner}

    return sorted(lost | {name for name in names if not there(name)})


def main(args: list[str]) -> int:
    if len(args) not in (2, 3):
        print(__doc__)
        return 64
    source, apk = Path(args[0]), args[1]
    dexdump = args[2] if len(args) == 3 else "dexdump"
    names: set[Name] = set()
    for file in sorted([*source.rglob("*.cpp"), *source.rglob("*.h")]):
        names |= names_in(file.read_text(encoding="utf-8"))
    dump = subprocess.run([dexdump, apk], check=True, capture_output=True,
                          text=True, errors="replace").stdout
    classes = defined_in(dump)
    gone = missing(names, classes)
    methods = sum(1 for name in names if name.method)
    # Finding nothing to look for is a broken search, not a clean APK.
    if not methods or not classes:
        print(f"jni: {methods} methods in {source}, {len(classes)} classes "
              f"in {apk}: nothing was checked")
        return 1
    for name in gone:
        print(f"jni: {name}: the C++ calls it, the APK doesn't have it")
    print(f"jni: {len(names) - methods} classes and {methods} methods named "
          f"by the C++, {len(gone)} missing; {len(classes)} classes in the APK")
    return 1 if gone else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
