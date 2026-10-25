"""The Termux:X11 builds, opened on Termux:X11."""

from __future__ import annotations

from .common import Failure, native, step, stream


class TermuxX11:
    """The project's own scripts that open a Termux build: run-termux.sh
    (the app) and qml-preview.sh (the preview build, under qmlpreview)."""

    @staticmethod
    def open(preview: bool = False) -> None:
        script = "qml-preview.sh" if preview else "run-termux.sh"
        with step("open on Termux:X11"):
            if stream(native("sh", script))[0] != 0:
                raise Failure(f"{script} failed (see the output above)")
