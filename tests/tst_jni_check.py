#!/usr/bin/env python3
# SPDX-License-Identifier: BSD-3-Clause
"""cmake/jni_check.py: the names it reads from C++, and what it says of an
APK that lost one.

    tst_jni_check.py <path to cmake/jni_check.py>
"""

from __future__ import annotations

import importlib.util
import sys
import unittest
from pathlib import Path

SCRIPT = Path(sys.argv.pop(1)) if len(sys.argv) > 1 else Path(
    __file__).resolve().parents[1] / "cmake" / "jni_check.py"
spec = importlib.util.spec_from_file_location("jni_check", SCRIPT)
assert spec and spec.loader
jni_check = importlib.util.module_from_spec(spec)
sys.modules["jni_check"] = jni_check
spec.loader.exec_module(jni_check)
Name = jni_check.Name

CPP = r'''
constexpr char kAccess[] = OWL_JNI_CLASS("AppAccess");
// OWL_JNI_CLASS("InAComment") and "com/some/Commented" aren't asked for.
const QString url = QStringLiteral("https://example.com/Path");  // "a/B"
bool granted() {
  return QJniObject::callStaticMethod<jboolean>(
      kAccess, "granted",
      "(Landroid/content/Context;Ljava/lang/"
      "String;)Z", context.object());
}
void stop() { QJniObject::callStaticMethod<void>(kAccess, "stop"); }
const QJniObject thread = QJniObject::callStaticObjectMethod(
    "java/lang/Thread", "currentThread", "()Ljava/lang/Thread;");
void listen() {
  env.registerNativeMethods(
      kAccess, {{"told", "(I)V", f}, {"left", "()V", g}});
  object.callObjectMethod("run", "(Lkotlin/jvm/functions/Function3;)V", x);
}
'''

DUMP = """
  Class descriptor  : 'Lcom/rocha/owlview/AppAccess;'
    #0              : (in Lcom/rocha/owlview/AppAccess;)
      name          : 'INSTANCE'
      type          : 'Lcom/rocha/owlview/AppAccess;'
    #0              : (in Lcom/rocha/owlview/AppAccess;)
      name          : 'granted'
      type          : '(Landroid/content/Context;Ljava/lang/String;)Z'
      name          : 'stop'
      type          : '()V'
      name          : 'told'
      type          : '(J)V'
      name          : 'left'
      type          : '()V'
"""

ACCESS = "com/rocha/owlview/AppAccess"


class JniCheck(unittest.TestCase):
    def test_reads_the_classes_the_calls_and_the_natives(self) -> None:
        self.assertEqual(jni_check.names_in(CPP), {
            Name(ACCESS),
            Name(ACCESS, "granted",
                 "(Landroid/content/Context;Ljava/lang/String;)Z"),
            Name(ACCESS, "stop"),
            Name(ACCESS, "told", "(I)V"),
            Name(ACCESS, "left", "()V"),
            Name("kotlin/jvm/functions/Function3"),
            Name("", "run", "(Lkotlin/jvm/functions/Function3;)V"),
        })

    def test_says_what_the_apk_lost(self) -> None:
        gone = jni_check.missing(jni_check.names_in(CPP),
                                 jni_check.defined_in(DUMP))
        self.assertEqual(gone, [
            Name("", "run", "(Lkotlin/jvm/functions/Function3;)V"),
            Name(ACCESS, "told", "(I)V"),  # There with another signature.
            Name("kotlin/jvm/functions/Function3"),
        ])


if __name__ == "__main__":
    unittest.main()
