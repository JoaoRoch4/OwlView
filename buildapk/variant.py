"""Which APK the run makes: the app, or a debuggable one beside it."""

from __future__ import annotations

from dataclasses import dataclass

from .common import user_home

# The app's package, and its classes' (android/build.gradle's namespace):
# the debuggable APK adds a suffix to the first, never to the second.
APP_PACKAGE = "com.example.qtmediaplayer"


@dataclass(frozen=True)
class Variant:
    """The release APK (the user's app) or a debuggable one (-D, the preset
    android-debug: a Debug build, so androiddeployqt runs Gradle's
    assembleDebug, whose build type adds the package suffix; -X, the
    RelWithDebInfo build, with a suffix of its own, .relDbg, since
    2026-11-20), each with its package, its key and its file."""

    debuggable: bool
    # The debuggable APK's package suffix (CMakeLists.txt hands it to
    # android/build.gradle).
    suffix: str = ".debug"

    @property
    def package(self) -> str:
        return f"{APP_PACKAGE}{self.suffix}" if self.debuggable else APP_PACKAGE

    @property
    def activity(self) -> str:
        """For am start -n: the package, then the class's full name (the
        class keeps the app's namespace in both)."""
        return f"{self.package}/{APP_PACKAGE}.PlayerActivity"

    @property
    def signed_name(self) -> str:
        if not self.debuggable:
            return "MediaPlayerApp-signed.apk"
        return f"MediaPlayerApp-{self.suffix.lstrip('.')}-signed.apk"

    @property
    def keystore(self) -> str:
        """The release key (Termux's ~/.android, mode 600, in no
        repository; the user keeps a copy; on the PC its copy in the PC's
        ~/.android) or Android's debug key (the PC's own there)."""
        name = "debug" if self.debuggable else "release"
        return f"{user_home()}/.android/{name}.keystore"

    @property
    def key_alias(self) -> str:
        return "androiddebugkey" if self.debuggable else "release"

    @property
    def keystore_pass(self) -> str:
        """apksigner's --ks-pass: the debug key's well-known password, the
        release key's from its file (never on a command line)."""
        if self.debuggable:
            return "pass:android"
        return f"file:{user_home()}/.android/release.pass"


_current = Variant(debuggable=False)


def current() -> Variant:
    """The variant this run makes (choose() sets it at start)."""
    return _current


def choose(variant: Variant) -> Variant:
    """Sets the variant the steps that follow install, open and follow;
    returns it."""
    global _current
    _current = variant
    return _current
