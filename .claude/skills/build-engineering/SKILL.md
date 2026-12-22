---
name: build-engineering
description: "Use when something is rebuilt with nothing edited (unity blocks, PCH, Gradle, the APK step, vcpkg ports), when ccache or a cloud cache misses and nobody knows why, when ninja re-runs CMake every build, when an edit does not reach the APK or a stale output survives, and before adding or changing a custom target, a stamp, a generated file, CMAKE_CONFIGURE_DEPENDS, a PCH, the unity packing, a static library, a cache or its key, a Gradle task, a committed TypeScript dist, or a Python zip/bytecode step, in OwlView, maestro, owl-stl or vkl."
---

# Build engineering

A build is a graph of steps and a set of caches. **Correct** means: a step runs when, and only when, something it reads changed. Speed follows from that; a build that repeats work has a wrong edge, a wrong input or a wrong cache key, and the fix is there, not in more cache.

Making a correct build faster: `build-optimization`. Running the cloud: `cloud-builds`, `cloud-tests`. The PC: `pc-build`.

- **Any cache question** (ccache, vcpkg, ThinLTO, Actions, Gradle, `.a` files): read [caches.md](caches.md) first.
- **Gradle, Kotlin, Java, TypeScript, Python steps**: read [languages.md](languages.md).

## The invariants

| Build | Must do | Must not do |
|---|---|---|
| Second one, nothing edited | only the always-run targets | compile, link, reconfigure, run Gradle |
| One `.cpp` edited | its block, the link, the APK step | any other block, the PCH, vcpkg |
| One header edited | the blocks that include it | blocks that do not |
| One file added | reconfigure, one block | shift other files between blocks |
| Clean, same sources | everything, from the caches | miss ccache |
| Clean, no caches | succeed | depend on a leftover of an older build |

OwlView's always-run targets: `format`, `ytdlp_zipapp`, `gallerydl_zip`, `MediaPlayerApp_prepare_apk_dir`. Each must leave its output untouched when nothing changed.

## Why was it rebuilt?

Find the reason before touching any file. Evidence disappears with the next build, so ask **first**, with a dry run:

```sh
B=build/build-no-op                         # on the phone, prefix each with: native
ninja -C $B -n -d explain 2>&1 | head -40   # what would run, and why; builds nothing
ninja -C $B -t query <output>               # its inputs: plain and | cause a rebuild, || only order
ninja -C $B -t deps <object>                # the headers the last compile really read
ninja -C $B -t missingdeps                  # generated files used without a dependency
```

| `-d explain` says | Cause | Look at |
|---|---|---|
| `older than most recent input X` | X was written | who wrote X: an edit, git, or a build step |
| `command line changed for X` | a flag, path or define | presets, toolchain, a value that varies |
| `output X doesn't exist` | an always-run target, or an output nobody creates | is it in the list above? |
| `output build.ninja older than … Y` | a configure input changed | Y; if a build wrote it, that is a loop |

The first line that names a **file** is the cause; the `is dirty` lines after it are consequences. If only `[0/1] Re-running CMake...` shows, the rest is unknown until the reconfigure is done: configure, then ask again. A dry run assumes every step changes its outputs, so it may list a step the real build skips.

After the fact: `$B/.ninja_log` (start ms, end ms, mtime, output, command hash) lists what ran; `ccache -s` says whether it hit.

**Rebuilt is not the same as missed.** ninja decides by date and command; ccache by content. A touched file recompiles with a ccache hit (cheap, but the link and the APK step still run). A miss means the text, the flags or the compiler changed: go to caches.md.

## Dependencies

- **`add_dependencies(a b)` and `DEPENDS <custom target>` are order-only**: b runs first, but its new output does not rerun a. (A library or executable target in `DEPENDS` does count: its file is known.) To make a step rerun, depend on the **file**, and declare it as `OUTPUT` or `BYPRODUCTS` of whoever writes it.
- **Every order edge costs parallelism.** A slow step hung on the app target makes its PCH and every source wait. Hang it on the step that consumes it (yt-dlp's and gallery-dl's zips hang on the APK step, not on `MediaPlayerApp`).
- **A target with no output runs every build.** Allowed when the question is outside the disk (did the branch on GitHub move?). Then: compute, compare, replace the file only if it differs.
- **Write only on change.** `configure_file`, `file(CONFIGURE)` and `file(GENERATE)` keep the date when the content is the same. `file(WRITE)`, a plain `open(…, "w")`, `cp` and `tsc` do not.
- **A stamp must cover all inputs**, the generating script and its options included, and be written last: a step that died halfway has no stamp.

### Configure loops

ninja re-runs CMake when any `CMakeLists.txt`, `include()`d file or `CMAKE_CONFIGURE_DEPENDS` entry is newer than `build.ninja`. So **nothing the build writes may be one of those**: written after the configure, it reconfigures the next build, every time. `ninja: error: manifest 'build.ninja' still dirty after 100 tries` is the same with a date in the future.

A preset edit is invisible to ninja: only `cmake --preset` applies it (the maestro does it by date). A cache variable **removed** from a preset stays in `CMakeCache.txt`; only `--fresh` or a clean drops it.

## Structure

**PCH.** Only third-party headers used by two or more sources; never a project header (one edit rebuilds the target). One more header in it rebuilds the whole target, so batch the changes. It gates **only its own target**: objects of other targets compile before or beside it, and each target that wants one needs its own. "The PCH compiles late" is therefore an order edge or another target's work, not the PCH.

**Unity blocks.** A block's text is its list of members, so moving one file changes two blocks and both miss ccache. What decides the blocks must be a function of the **sources only**. Members are edited in place and never listed by hand; every `.cpp` whose header has `Q_OBJECT` ends with `#include "moc_<name>.cpp"  // IWYU pragma: keep`. A block of one file is right only for a file at the budget, a name clash, or `main.cpp`: `<build>/unity-blocks.txt` says which. A target missing from that file is not in blocks at all.

**Static library boundary.** Code of another repository that changes by commit (owl-stl, vkl) compiles in its own project and enters as an imported `.a`: a new `.a` only relinks. The cost: its key must name everything that shapes it, and a changed public header still recompiles its includers. Same commit for headers and `.a`, or the ODR breaks silently (`cmake/owl.cmake` checks the version). Code edited daily with the app stays in the app.

**Where things may live.** In the build dir: what a clean may delete. Beside it (`build/ownlibs/<dir>/`): what must survive one, and then it needs a key. In git: only generated files with a check that they match (`src/ts/dist`). In a watched folder (`ports/<port>/`, `triplets/`): nothing but its own files, since each byte is hashed.

## Worked example: blocks that recompiled with nothing edited

`cmake/unity_blocks.py` merged fast blocks after each build, by the seconds in `.ninja_log`, and left a stamp in `CMAKE_CONFIGURE_DEPENDS`. Three errors in one step:

1. **A measurement as an input.** Compile times vary on a hot phone, so each build found another plan.
2. **A build output watched by the configure.** The stamp made the next build reconfigure.
3. **A key that moved.** A merged block is new text: ccache had never seen it.

The fix: the sources alone decide (path order, size budget, clashing names), and `<build>/unitybuild/blocks.tsv` keeps each file's block. A new file joins a block with room. Times are still recorded, for the report only. The proof is a test that packs twice with different times and expects the same blocks (`tests/tst_unity_blocks.py`).

The general rule: **clocks, times, random order, absolute paths, the machine's load and the network never decide what is compiled together or what goes into a key.**

## Proving a build change

"It compiled" proves nothing about the graph. Before saying a build change works, run and report:

1. Build. Then build **again with no edit**: no compile, no link, no `Re-running CMake`, and the maestro says `Gradle didn't run: the APK was up to date`.
2. Edit one `.cpp` (really change it): one block, one link.
3. Edit the thing the change is about (a preset, a port, a Kotlin file): it **reaches the output**. A build that never reruns passes step 1 too.
4. Clean build with a warm cache: `ccache -z`, build, `ccache -s`.
5. Packing or generating script: run it twice, same bytes.

If only a cloud session or the PC was available, say which steps were not proven on the phone.

## Hard rules (the user's)

- On the phone: `native maestro B -B`, whole line, `-j 3`, one heavy job at a time. Tests run in the cloud, never there.
- **No cache is deleted or renamed without the user asking.** `-c` is not a diagnosis: it destroys the evidence.
- No new platform, toolchain, triplet or dependency without asking; removing one too. After the second failed attempt, stop and ask.
- Chain with `&&`; never install after a failed build. Never say it compiled without compiling.
- Never `QT_NO_PACKAGE_VERSION_CHECK`; host and target Qt are the same version.
- A project's build scripts live in the project. All build dirs under `build/`.

## Common mistakes

| Mistake | Instead |
|---|---|
| Clean "to be safe", then the problem is gone and unexplained | `-n -d explain` first |
| Adding a cache over a step that should not have run | fix the edge |
| Testing with `touch` and calling it an edit | change the text: `touch` hits ccache |
| `DEPENDS my_custom_target` to pass a file along | `DEPENDS` the file |
| Checking only that nothing reruns | also that a change gets through |
| A `foreach(target …)` that skips unknown names | fail, or list what was skipped: a renamed target drops out silently |
| Judging speed by adding `.ninja_log` times | they vary with heat; compare what ran and the hit rate |
