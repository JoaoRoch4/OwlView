# Caches

Read with [SKILL.md](SKILL.md). The recurring error is to treat "the cache" as one thing. There are several, each with its own key, home and way to die, and a remedy for one harms another.

## Before touching a cache

Answer these four, from evidence, not memory:

1. **Which cache** should have answered? (table below)
2. **Was it asked?** A step that never ran did not miss.
3. **Which part of the key changed?** Text, flags, compiler, path, commit, triplet, key name.
4. **Was it saved and restored?** In the cloud, read both steps of the previous and the current run.

Then fix the part that varies. Deleting a cache answers none of them, makes the next build cold (vcpkg on the phone: more than 3 hours) and needs the user's request.

## The caches

| Cache | Lives in | Key | Dies by |
|---|---|---|---|
| ninja's state | `<build>/.ninja_log`, `.ninja_deps` | date of each input, hash of the command | `-c` |
| Unity blocks | `<build>/unitybuild/blocks.tsv` | the sources' paths | deleting it: blocks are packed afresh and ccache misses |
| PCH | `<build>/CMakeFiles/<target>.dir/` | as an object: headers, flags | `-c`; must be the same compiler that made it |
| ccache | ccache's own dir, shared by all build dirs | preprocessed text or (direct mode) sources and headers, flags, compiler, and the working dir unless `CCACHE_NOHASHDIR` | its size limit |
| ThinLTO | `<build>/thinlto-cache` (`*-max`) | the modules' content | `-c`, size and age policy |
| vcpkg binary cache | vcpkg's archives | the ABI hash of each port | nothing in the build |
| vcpkg installed | `build/vcpkg_installed/<triplet>`, one for every preset of the triplet (since 2026-12-23; the cloud's presets keep `<build>/vcpkg_installed`) | maestro's stamp against the dates of manifests, presets, `ports/`, `triplets/` | nothing in the build: `-c` keeps it |
| owl-stl and vkl `.a` | `build/ownlibs/<build dir>/`, `key.txt` | cache settings, compiler, Qt version, `OWL_STL_COMMIT`, the ABI files of their libraries | another key starts it over; `-c` keeps it |
| Gradle build cache | `~/.gradle/caches/build-cache-1` | each task's inputs | Gradle's own cleanup |
| yt-dlp, gallery-dl | `<build>/ytdlp`, `<build>/gallerydl` | commit (gallery-dl: plus pins and sources) | `-c` |
| Actions caches | GitHub, per repository | the `key:` name **and** the `path:` list | 7 days unused, the 10 GB cap, `prune-caches.sh` |

The maestro also empties the build dir by itself (`unitybuild/` stays) when the compiler or the toolchain file changed: ninja cannot see a compiler swapped behind the same path, and a clang refuses another's PCH.

## ccache

```sh
ccache -z                                   # zero the counters (not the cache)
native maestro B -B                         # or the one step under suspicion
ccache -s -v                                # direct, preprocessed, misses, uncacheable
CCACHE_LOGFILE=/path/log <the one compile>  # then: grep Result: /path/log
```

Run `ccache` where the build ran (`native ccache -s` on the phone; the container has another cache dir). The variables come from the preset's `environment`: a bare `ninja` in a shell without them keys differently and pollutes the measurement. Build with `cmake --build --preset <name>`.

| Statistics | Meaning | Look at |
|---|---|---|
| Hit, but ninja compiled | dates changed, text did not | who touched the file (SKILL.md) |
| Miss on one block | that block's text, or a header of it, changed | correct after an edit |
| Miss on two or more blocks after adding or moving a file | the packing shifted | `unity-blocks.txt` before and after; is `blocks.tsv` there? |
| Miss on the whole target | PCH, a flag, a define, the compiler | `-t commands` of one object, before and after |
| Miss in a second build dir or worktree only | absolute paths in the key | `CCACHE_BASEDIR`, `CCACHE_NOHASHDIR` |
| `Could not use precompiled header` | `CCACHE_SLOPPINESS` lost `pch_defines,time_macros` | the environment; with clang also `-Xclang -fno-pch-timestamp` |

- **A define that varies** (date, commit, version, run id) in the flags of a target misses all of it. Put it in a generated header that one `.cpp` includes, as `cmake/appversion.cmake` does.
- **`CCACHE_NOHASHDIR` is not free.** It lets build dirs share objects, but two dirs with the same PCH command can receive each other's PCH, which names the other dir's files. OwlView sets it; the maestro's cloud must not (it has `build-fedora` and `build-fedora-tests`, and it happened). Never copy the setting between projects.
- **Hit rate alone misleads.** 100% of 60 objects recompiled with nothing edited is still a broken graph.

## vcpkg

The ABI hash covers the port's folder, the triplet and its toolchain, the compiler, the features, the dependencies' hashes and vcpkg's own scripts and tools.

- One byte in `ports/<port>/` (a README, a comment) rebuilds that port and everything above it. Notes go in `ports/CLAUDE.md`.
- One byte in a triplet rebuilds **every** port. OwlView, maestro and the phone's `~/vcpkg-triplets` hold the same copies: change the three together, with the user's yes.
- vcpkg stays at `.github/vcpkg-commit`; another checkout, or losing `VCPKG_FORCE_SYSTEM_BINARIES`, changes the hashes.
- A default feature added to one manifest changes the hash of a shared port (FFmpeg) too.
- What changed: compare `<installed>/<triplet>/share/<port>/vcpkg_abi_info.txt` of the two builds, line by line. It lists every input.

## ThinLTO

Its flags must be in `CMAKE_MODULE_LINKER_FLAGS_RELEASE`: on Android the app is a MODULE. An old entry once linked relocations Android cannot apply: `llvm-readelf -d <so> | grep AUTH` must print nothing; `native maestro B -xc -B` fixes it.

## GitHub Actions

Two kinds, two key designs:

| Kind | Examples | `key` | `restore-keys` |
|---|---|---|---|
| **Cumulative**: an old one is partly useful and never wrong | ccache, vcpkg archives, `unitybuild/`, ThinLTO | changes every run (`run_id`) or with the content (ABI hashes) | the prefix: newest wins |
| **Exact**: an old one is wrong | `node_modules`, a downloaded Qt | hash of the lockfile, or version plus the script's hash | none |

- **A key is written once.** A fixed key on a cumulative cache is never saved again after its first hit: it ages forever with green steps.
- **Changing `path:` changes the cache's version**, so the next run restores nothing. A new path gets its own cache step.
- **A key's name lives in three places**: `key`, `restore-keys` and the argument of `prune-caches.sh`. One forgotten: it restores nothing, or prunes the live one.
- Compiler and NDK versions belong in the name; the runner's image, only if it changes the content.
- `actions/cache` alone does not save when the job fails. Use `restore` and `save` apart, the save with `if: ${{ !cancelled() }}`.
- A cache made on a branch is not visible to `main`; one of `main` is visible to all. A cold branch run is not evidence about `main`.
- A path with `..` is refused with only a warning.

## Designing a key

1. List **everything the step reads**: sources, the script itself, its options, tool versions, environment, pins. What is missing gives a **stale hit**, worse than a miss, since nothing looks wrong.
2. Remove what does not change the output: absolute paths, dates, order, times. What is left over gives **false misses**.
3. Hash contents, not dates, once it leaves one machine: a checkout gives every file a new date.
4. Write the key **last**, after the output, and the output through a temporary file and a rename.
5. Test both ways: same input hits; **each** input in the list, changed alone, misses.

Known gap: the keys of `ytdlp_zipapp.py` and `gallerydl_zipapp.py` do not include the script or `--optimize`. After changing either, delete `<build>/ytdlp/built-commit` or `<build>/gallerydl/built`.

`owl_import_ownlibs()` in `cmake/owl.cmake` is the model to copy: settings, compiler, versions and file hashes in one text, compared whole, written after the build; a local source (`FETCHCONTENT_SOURCE_DIR_*`) skips the shortcut.

## Red flags

Stop and go back to the four questions when thinking:

- "Clean the cache and see" / "just `-c` it"
- "It must be ccache" (without `ccache -s`)
- "The cache step is green, so it works" (green also means *nothing found*)
- "Rename the key to start fresh"
- "It was slow, so it missed" (or hot, or low on memory)
- "It is only a comment" in a triplet or a port
