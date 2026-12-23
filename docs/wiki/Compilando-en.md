# Building

[Português](Compilando.md) · **English**

There are three places to build: the **phone** (native Termux), a **Fedora PC** and **GitHub Actions**. The release APK is always signed on the owner's machine, never in the cloud.

## On the phone (native Termux)

The project lives in the Fedora container (proot) inside Termux, but builds run in native Termux, through the `native` command: Termux's Qt 6.12.1 is the host, the official Qt 6.12.1 `android_arm64_v8a` is the target, with NDK r30 (patched to swap its clang, lld and llvm-ar for Termux's LLVM 23 ones) and Termux's vcpkg. **The host and the target must be the same version:** the host's `qmlcachegen` generates C++ and bytecode tied to its own version, and 6.12.1 changed both. The phone and the cloud use 6.12.1 on both sides.

The build tool is **maestro** ([JoaoRoch4/maestro-build](https://github.com/JoaoRoch4/maestro-build)), a separate tool that kept the letters of the old `buildApk.py` (the script and the `buildapk/` package left the repository on 2026-12-05). From the Fedora container, it runs in native Termux through `native`:

```sh
native maestro B           # build, sign, install via adb (-r -g) and open
native maestro B -C        # build plus the checks; any finding stops before installing
native maestro B -x        # maximum optimization (ThinLTO, -O3, QML compiled to C++)
native maestro B -D        # debuggable APK, .debug package (side by side with the app)
native maestro B -X        # debuggable RelWithDebInfo, .reldebug package
native maestro B -A        # all three variants, signed and installed, none opened
native maestro B -t        # the Linux build for Termux:X11 (build/build-termux/)
native maestro B -c        # start the build folder over (except unitybuild/)
native maestro help        # every option; native maestro usage: the commands and examples
```

The letters combine (`-xC`, `-Ag`). `-B` hands the terminal back right away and leaves the build running; the log goes to `logs/buildApk-<preset>-<data>.log`. With no arguments, maestro opens a menu, which is meant for a Termux terminal: through `native`, which has no input, always pass the whole command line (and `-P <porta>` for the adb port). Every signed APK is also copied to `ready-apk/<pacote>-<versão>.apk`.

Just the build, without the script: `native sh -c 'cmake --preset android && cmake --build --preset android -j 3'`.

**Memory and heat:** Android's lmkd kills Termux (and the container with it) when memory runs out, and the phone lowers its clock when it heats up. Build with `-j 3`, check `MemAvailable` first and run one heavy job at a time.

### Running on Termux:X11

`native maestro B -t` builds the `termux` preset (Termux's Qt as Linux, Qt Multimedia on GStreamer) into `build/build-termux/`, and `./run-termux.sh` opens the app in Termux:X11 with Openbox maximizing the window. `./qml-preview.sh` reloads the saved QML into the running app, without a build (the preview build, `build/build-termux-preview/`, comes from `native maestro B -p`).

## In the cloud

```sh
native maestro B -g        # build-apk.yml builds; the phone downloads, signs and installs
native maestro B -Ag       # all three variants from the cloud
gh workflow run build-apk.yml --ref main -f lint_only=true   # qmllint only
gh workflow run tidy.yml   # clang-tidy, by hand only (about 19 min)
```

`build-apk.yml` keeps between runs the ccache, the vcpkg libraries, the Ubuntu packages and, in a separate `builddir-*` cache, the unity blocks with their timings and the ThinLTO cache. The cloud's vcpkg is pinned to the commit in `.github/vcpkg-commit`, the same as Termux's vcpkg. The cloud also builds with clang 23 (`apt.llvm.org`), instead of the NDK's clang 21.

## On the PC

The Fedora PC uses the `pc-*` presets (Qt from the official installer in `/opt/Qt/6.12.0`, the official NDK r30) or maestro itself, which detects the PC. The build, signing and adb-over-Tailscale workflow is the `pc-build` skill (`.claude/skills/pc-build/`). In Android Studio, only the debug variant: `docs/android-studio.md`.

## Configuration

| Item | Value |
| --- | --- |
| minSdk / target / compile | 36 / 37 / `android-37.2` |
| NDK | r30 (`30.0.16248370`) |
| AGP / Gradle / Gradle's JDK | 9.4.1 / 9.9.4 / 27 in the cloud, 25 on the phone (Java 17 target) |
| vcpkg | triplet `arm64-android36` (static, `c++_shared`), host `arm64-termux`; the `owl` stl compiled from source into `.a` files (`cmake/owl.cmake`) |
| Compiler | LLVM 23 everywhere (phone, cloud, `termux*` presets) |
| Build folders | `build/build-no-op` (`android` preset), `build/build-<preset>` for the others |
| Rendering | OpenGL ES (Vulkan turns the video area red) |

- **Our own FFmpeg:** `ports/ffmpeg/` overlays vcpkg's port; shared, TLS through mbedTLS, and its five `lib*.so` replace Qt Multimedia's in the APK. No OpenSSL goes into the APK.
- **Faster builds:** PCH (Qt, std and reflect-cpp headers; never a project header), ccache, QML as bytecode (`MEDIAPLAYER_QML_AOT` compiles the bindings to C++) and **unity blocks** across the whole build: `cmake/unity_blocks.py` packs the sources into blocks by size and never puts two together that share a local name. `<build>/unity-blocks.txt` lists the blocks; `-DMEDIAPLAYER_UNITY=OFF` turns them off.
- **Blocks stay where they are:** `<build>/unitybuild/blocks.tsv` keeps each build folder's blocks with each block's compile time. A new file opens a block of its own, instead of shifting all the following ones (which made ccache miss on almost all of them). After each build, two fast blocks that fit together within the slowest block's time are merged in the next build. maestro's `-c` deletes the build folder except `unitybuild/`.
- **Linker:** lld (LLVM 23's, through the NDK patch). In `-x` builds (ThinLTO) it keeps a cache in `<build>/thinlto-cache` (up to 2 GB, 1 GB in the cloud), which makes linking incremental. On Android the app is a module (`qt_add_executable` becomes `add_library(MODULE)`), so link flags take effect through `CMAKE_MODULE_LINKER_FLAGS_*`.
- **Formatting:** every build runs clang-format first (`MEDIAPLAYER_AUTO_FORMAT`); `format` and `format-check` targets.

## Signing and installing

- The release app is signed with the owner's release key, which is in no repository. Without it the app can never be updated again.
- The debuggable APKs (`.debug`, `.reldebug`) are separate packages, signed with the debug key, and live alongside the app.
- Installing is via adb (`install -r -g`), with `rish` (Shizuku) as a fallback. **Never** through the Android installer (Play Protect).
- On an `INSTALL_FAILED_UPDATE_INCOMPATIBLE`, don't uninstall: that wipes the playlists, the positions and the settings.

## The old build script

`buildApk.py` and the `buildapk/` package moved out of the repository on 2026-12-05 and nobody maintains them anymore. Their rules (signing, installing, logs, `ready-apk/`) are the ones maestro follows; how maestro works is in the `CLAUDE.md` of its own repository.
