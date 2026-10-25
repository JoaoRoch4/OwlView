"""Signing the APK: the release key, or the debug key for the debuggable one."""

from __future__ import annotations

from pathlib import Path

from .common import Failure, step, stream, termux
from .targets import Target


def sign(target: Target) -> None:
    """Signs the APK with its variant's key: the release key (2026-10-25,
    the user's request; Termux's ~/.android/release.keystore and
    release.pass, mode 600, in no repository; the user keeps a copy: without
    it the app can never be updated) or, for the debuggable APK (-D, a
    package of its own), Android's debug key."""
    variant = target.variant
    with step("sign (debug key)" if variant.debuggable else "sign"):
        # No fallback to the debug key for the app: its APK can't go over the
        # installed, release-signed one.
        missing = [path for path in (variant.keystore,
                                     variant.keystore_pass.removeprefix("file:"))
                   if not path.startswith("pass:") and not Path(path).exists()]
        if missing:
            raise Failure(f"no {' and no '.join(missing)} (see CLAUDE.md, "
                          "\"Release key\")")
        # PKCS12: the key's password is the store's.
        code, _ = stream(termux(
            "apksigner", "sign", "--ks", variant.keystore, "--ks-key-alias",
            variant.key_alias, "--ks-pass", variant.keystore_pass, "--out",
            str(target.signed_apk), str(target.unsigned_apk)))
        if code != 0:
            raise Failure("apksigner failed")
    size_mb = target.signed_apk.stat().st_size / 1e6
    print(f"APK: {target.signed_apk} ({size_mb:.1f} MB, {variant.package})")
