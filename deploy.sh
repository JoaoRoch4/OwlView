#!/bin/bash
# The old entry point, kept for the notes that name it: buildApk.py builds,
# signs, installs with adb (or rish) and opens the app. Same options.
exec python3 "$(dirname "$0")/buildApk.py" "$@"
