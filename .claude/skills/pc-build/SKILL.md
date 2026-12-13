---
name: pc-build
description: "Build, sign and install the APK from the Fedora PC (~/qtmobilemedia): the pc-* presets, ./buildApk.py's on_pc() mode, apksigner with the release key, adb over Tailscale."
---

# Building on the Fedora PC

The Fedora PC (`~/qtmobilemedia`) builds the APK with the `pc-*` presets. **Since 2026-12-05 `buildApk.py` and `buildapk/` are out of the repository** (in the phone's `~/projects/archive/Legacy/`; the build is the maestro, `JoaoRoch4/maestro-build`, whose `Host::on_pc()` runs the `pc-*` presets): what follows describes the old script. Until then `./buildApk.py` worked here too (2026-11-10): `on_pc()` (no Termux folders, no `native`) runs every command locally, maps `android`/`-x`/`-D` to `pc-android`/`pc-android-max`/`pc-android-debug`, loads `qtmediaplayer.conf` itself, skips the battery and the boost, signs with the PC's `~/.android` keys and installs over the PC's adb (`-P PORT` connects to `192.168.1.3`, then `100.91.24.11`); `-t`/`-p`/`-u` are refused. On Windows (`on_windows()`) it stops at once: no Windows presets.

By hand: first `set -a; . ~/.config/environment.d/qtmediaplayer.conf; set +a` (the graphical session loads it by itself), then `cmake --preset pc-android && cmake --build --preset pc-android` (about 75 s from scratch with the vcpkg libraries cached). The APK comes out unsigned (`build/build-no-op/android-build/build/outputs/apk/release/android-build-release-unsigned.apk`) and is signed on the PC with the release key (`~/.android/release.keystore` and `release.pass`, mode 600, in no repository, the same as Termux's): `apksigner sign --ks ~/.android/release.keystore --ks-key-alias release --ks-pass file:$HOME/.android/release.pass --out <signed> <unsigned>` (`~/Android/Sdk/build-tools/37.0.0/apksigner`), then `adb install -r`.

adb reaches the phone over Tailscale from anywhere: `adb connect 100.91.24.11:<port>`, the wireless-debugging port `adb mdns services` shows (it changes when wireless debugging restarts; never toggle it).

The release key is `~/keys/joao.jks`'s key since 2026-12-13 (SHA-256 `a54725fd…`), copied as `~/.android/release.keystore` (PKCS12, alias `release`, the password in `release.pass`); the key before it (`3db0fda9…`) was lost when the phone's Termux was formatted. Sign only with `~/.android/release.keystore` (the key's history: `done.md`, "A chave de release no PC").

The rest of Phase A (`docs/superpowers/specs/2026-10-19-pc-workflow-design.md`, `docs/superpowers/plans/2026-10-20-pc-workflow-fase-a.md`) isn't done: no `buildPc.py`, no emulator presets.
