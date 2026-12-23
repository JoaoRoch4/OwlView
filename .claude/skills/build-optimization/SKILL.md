---
name: build-optimization
description: "Use when a QtMediaPlayer build is slow or slower than before, when ccache misses after a small change, when the cloud's Build APK, Tests or X11 run out of time or disk, when a step re-runs CMake or vcpkg unexpectedly, when the APK grows, or before changing presets, PCH, unity blocks, linker flags, caches or the workflows' cache steps."
---

# Build optimization

Every speed-up here is less work, never more priority: on the phone the
limit is thermal throttling and memory (lmkd kills Termux), in the cloud
it is minutes, disk and the 10 GB cache budget. Measure first, change one
lever, measure again.

## Measure before changing anything

| Question | Where the answer is |
|---|---|
| Which targets cost the time | `<build>/.ninja_log` (ms start, ms end, mtime, path): sum per path; an entry under 3 s is a ccache hit |
| Did ccache hit | `ccache --show-stats` (the cloud's build step prints it); a block that hit takes under 3 s |
| Why a step re-ran CMake | ninja prints `[0/1] Re-running CMake...`: something in `CMAKE_CONFIGURE_DEPENDS` changed (a stamp, a preset, `cmake/unity_blocks.py`) |
| Gradle / androiddeployqt | `logs/gradle-<preset>-<date>.log`, the `gradle and java` step of the maestro (`native maestro B`); androiddeployqt spends ~29 s reading 87 libs' dependencies, ~18 s copying (only after `-c`) |
| The cloud | `gh run view <id> --log`; the job's annotations name a timeout or `No space left on device` |

Slowest blocks of the last build, from the container:
`awk 'NR>1 && $4 ~ /Unity/ {print ($2-$1)/1000, $4}' build/build-max/.ninja_log | sort -rn | head`

## The levers (what each one is, where it lives)

- **PCH**: Qt, std and `rfl/json.hpp` headers used by 2+ sources; **never a project header** (one edit would rebuild everything). Another PCH for the QML modules.
- **Unity blocks** (`cmake/unity.cmake`, `cmake/unity_blocks.py`): every source and the QML's C++ compile in blocks packed by size. The state `<build>/unitybuild/blocks.tsv` keeps the blocks and their compile times, so a new file joins a block with room, or opens one, instead of shifting every block after it (shifted blocks = ccache misses everywhere). The times are only a report: until 2026-12-22 they merged fast blocks after each build, and their jitter recompiled blocks with nothing edited. `./buildApk.py -c` keeps `unitybuild/`. Edit members in place; never place files in blocks by hand.
- **ccache**: `CCACHE_BASEDIR`, `CCACHE_SLOPPINESS` (pch_defines, time_macros, include_file_mtime/ctime), `-fno-pch-timestamp`. A key is the block's text: keep block contents stable.
- **ThinLTO cache** (`-x` presets): `-Wl,--thinlto-cache-dir=<build>/thinlto-cache` with a size policy. On Android the app is a MODULE library (`qt_add_executable` becomes `add_library(MODULE)`), so the flags must be in `CMAKE_MODULE_LINKER_FLAGS_RELEASE`, not only `SHARED`.
- **owl-stl and vkl** (`cmake/ownlibs/`, `cmake/owl.cmake`): compiled by a project of their own into `build/ownlibs/<build dir>/`, imported as `.a` files; `-c` keeps them, and only a new key (commit, compiler, flags, Qt, their vcpkg libraries) compiles them again.
- **Linker**: lld (it has the ThinLTO cache; mold has none).
- **QML**: bytecode unless `MEDIAPLAYER_QML_AOT`. Host and target Qt must be the same version (qmlcachegen's output is tied to it): never `QT_NO_PACKAGE_VERSION_CHECK` to mix them.
- **APK size**: every QML imports `QtQuick.Controls.Material`, never plain `QtQuick.Controls` (that deploys all five styles, 12 MB). Gradle: `keepDebugSymbols += ['**/*.zip.so']` (youtubedl's zips are not ELF; strip failed on each).
- **Phone**: `-j 3`, check `MemAvailable`, one heavy job at a time, nothing heavy when the phone is hot.

## The cloud

- **Caches**: ccache per preset, vcpkg archives, the Android Qt and desktop Qt (`qt-android-*`, `qt-desktop-*`), and `builddir-*` (`unitybuild/` and `thinlto-cache/`). A cache's version includes its `path:` list: adding a path to an existing cache makes the next run restore nothing. New paths get a cache step of their own.
- **No reconfigure inside a run**: nothing the build writes is in `CMAKE_CONFIGURE_DEPENDS` (the unity blocks' replan stamp was, until 2026-12-22: the qmllint step re-ran CMake, vcpkg and the merged blocks).
- **After the caches are cleared** everything builds from nothing (vcpkg ~18 min): disk and time limits were set for cached builds. Build APK frees the runner's disk first. Refill everything at once with `gh workflow run warm-caches.yml`.
- **Pushing to main cancels the running Build APK/Tests/X11 of the same group** (`cancel-in-progress`): hold workflow commits until a build someone waits for (an APK to install) ends, then push.
- **Eviction**: a cache unused for 7 days goes, and past 10 GB the oldest; `.github/prune-caches.sh` keeps only the newest of each prefix.

Running, watching and auditing the cloud's workflows: the `cloud-builds` skill.

## Common mistakes

| Mistake | What happens | Instead |
|---|---|---|
| Packing unity blocks in path order only | one new file shifts every later block: ccache misses nearly all | keep the state; new files get their own block |
| Linker flags only in `CMAKE_SHARED_LINKER_FLAGS_*` | the app (a MODULE) links without the cache, `-O2`, ICF or the jobs cap | set MODULE too |
| A new path in the ccache cache step | its version changes: the next run starts cold | a separate cache step |
| Writing a CMake-watched stamp after the build | the next build reconfigures with nothing edited | never watch what a build writes |
| Measured times deciding what is compiled together | every build finds another plan, and ccache misses | decide from the sources only |
| Mixing host 6.12.0 and target 6.12.1 | AOT C++ fails (`QTypeRevision`), bytecode version mismatch | same version on both sides |
| A project header in the PCH | every edit rebuilds the whole app | only third-party headers |
| Clearing the caches, then judging a slow run | the run is cold, not slower code | compare cached against cached; run `warm-caches.yml` |

History and measurements: `docs/otimizacoes-2026-10-25.md`, `done.md`, the `CLAUDE.md` section "Configuração do build".
