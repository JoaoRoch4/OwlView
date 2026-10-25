"""The release key, and signing the APK with it."""

from __future__ import annotations

from pathlib import Path

from .common import Failure, TERMUX_HOME, step, stream, termux
from .targets import Target


# The release key (2026-10-25, the user's request; the debug key until then).
# Both files stay in Termux's home, mode 600, never in a repository; the user
# keeps a copy of the keystore: without it the app can never be updated.
KEYSTORE = f"{TERMUX_HOME}/.android/release.keystore"


KEYSTORE_PASS = f"{TERMUX_HOME}/.android/release.pass"


KEY_ALIAS = "release"


def sign(target: Target) -> None:
    """Signs the APK with the release key."""
    with step("sign"):
        # No fallback to the debug key: its APK can't go over the installed,
        # release-signed app.
        if not (Path(KEYSTORE).exists() and Path(KEYSTORE_PASS).exists()):
            raise Failure(f"no release key: {KEYSTORE} and {KEYSTORE_PASS} "
                          "(see CLAUDE.md, \"Release key\")")
        # PKCS12: the key's password is the store's.
        code, _ = stream(termux(
            "apksigner", "sign", "--ks", KEYSTORE, "--ks-key-alias", KEY_ALIAS,
            "--ks-pass", f"file:{KEYSTORE_PASS}", "--out",
            str(target.signed_apk), str(target.unsigned_apk)))
        if code != 0:
            raise Failure("apksigner failed")
    size_mb = target.signed_apk.stat().st_size / 1e6
    print(f"APK: {target.signed_apk} ({size_mb:.1f} MB)")
