# Gradle, Kotlin, Java, TypeScript, Python

Read with [SKILL.md](SKILL.md). The invariants are the same; what changes is **who decides that a step is current**: ninja by date, Gradle by content, `tsc` by nothing, Python by what the `.pyc` header says.

## The APK step (ninja around Gradle)

Two layers decide, and they are diagnosed apart.

**1. ninja: does the APK step run?** Qt makes `android-build/<app>.apk` one custom command: androiddeployqt, then Gradle. It runs when the app's `.so`, the deployment settings or a file named in its depfile (`android-build/<app>.d`) is newer. From Qt's source, the depfile lists the files androiddeployqt **copied**: `android/**`, the libraries, the settings. Hence:

- any relink runs the APK step. Gradle on a no-edit build is usually a C++ step that ran: find that one first;
- a file **generated straight into** `android-build/` is not in it. yt-dlp's and gallery-dl's zips are `BYPRODUCTS` of their targets and `DEPENDS` of the APK's command (`mediaplayer_zips_before_apk`); any other one does not start the step;
- androiddeployqt **deletes** from every folder that `android/` or Qt's template also has (`res/`, `src/`, `assets/`) what they lack. A generated file needs a top folder of its own that `build.gradle.kts` reads (`ytdlp-res/`, `gallerydl-assets/`). In `res/raw/`, yt-dlp was gone before Gradle ran, and the APK shipped the library's old one with every step green (until 0.1.79). Check the APK, not the log;
- a file **added** to `android/` is not listed until the next run.

**2. Gradle: which tasks run?** By content, so `touch` changes nothing. `native maestro B` ends with `Gradle didn't run: the APK was up to date` or `tasks: N executed, N up-to-date, …`; `logs/gradle-<preset>-<date>.log` has the info level:

```sh
grep -A3 "is not up-to-date because" logs/gradle-<preset>-<date>.log
grep -A2 "Caching disabled for task" logs/gradle-<preset>-<date>.log
```

| Task outcome | Meaning |
|---|---|
| `UP-TO-DATE` | inputs and outputs as the last run left them |
| `FROM-CACHE` | output fetched by key (normal after a clean) |
| `NO-SOURCE`, `SKIPPED` | nothing to do |
| none | it ran; the log says which input changed |

Writing a task (`android/build.gradle.kts`):

- Declare **every** input and output (`inputs.file`, `inputs.property`, `outputs.file`). With no outputs it runs every time; with an undeclared input it stays `UP-TO-DATE` on stale data.
- No clock, commit or random value in an input or a `BuildConfig` field: it recompiles all the Kotlin that sees it.
- Use the `Provider` API, not a file read during configuration.
- `org.gradle.caching=true` stays; the configuration cache stays off (the Kotlin task could not be stored in it, 2026-11-20). `~/.gradle/gradle.properties` wins over the project's.
- Edit `android/`, never `android-build/`: it is overwritten. A `.kt` removed from `android/src` is removed from the copy by the configure (`CMakeLists.txt`).

Versions and errors: the `gradle` skill.

## Kotlin and Java

- **The module boundary is the ABI.** Checked with Kotlin 2.4.21: changing the body of a function recompiles its module only; adding a top-level function recompiled the dependent module too, even a `private` or `internal` one.
- A Kotlin function declared **without a return type** has its type inferred from the body, so a body edit can change the ABI. Give public functions explicit types.
- In a mixed module Kotlin compiles first and reads the `.java` sources: a Java edit reruns the Kotlin task too. OwlView has no `.java`; keep it that way.
- Four versions must agree, and they are different things: the JDK that runs Gradle (25), the bytecode target (17), the Kotlin plugin and `kotlin-bom` (the same number).
- **JNI is outside the graph.** No step relates a C++ signature string to the Kotlin method, so a clean build proves nothing; it fails at run time. See `android-kotlin-jni`.

## TypeScript

`src/ts/dist/` is generated **and** committed, so the app's build needs no Node. The check is that they match:

```sh
cd src/ts && npm ci && npm run check && npm run build && npm test && git diff --exit-code -- dist
```

- **`tsc` rewrites every output, equal or not.** The new date makes ninja redo the resource, the link and the APK step. Run `npm run build` when a `.mts` changed, not as a habit.
- **`tsc` never deletes.** A renamed `.mts` leaves the old `.mjs` in `dist/`, and `git diff` does not complain: `git rm` it.
- **No `incremental` here.** With it, a deleted output is not made again while `.tsbuildinfo` exists. If a project uses it, the file lives inside `outDir`, and both are deleted together.
- Type-check and emit are two configs: a green `build` with a skipped `check` proves only half.
- `npm ci`, never `npm install`, in a build. `node_modules` is per platform (the compiler is a native binary): the container's does not serve Termux.
- In the cloud, `node_modules` is an exact cache: key on the lockfile, no `restore-keys`.
- ImageBoardHelper commits its built script: edit `src/`, run the build, and `npm run check` fails if they differ. No build date in the output, or it never matches.

Syntax and contract: the `typescript` skills.

## Python

**As a build tool** (`cmake/*.py`, `tools/`): the script is an input of what it makes. Put it in `DEPENDS`, or in the key. Sort every directory listing and set, write through a temporary file and `os.replace`, and only when the content differs. Fail with a non-zero code: a caught exception that leaves the old output is a stale build. Standard library only, unless the user agrees; it runs in Termux, in the container and in the cloud.

**As something compiled** (yt-dlp and gallery-dl inside the APK): `compileall` makes `.pyc`, and the header mode decides who notices an edit.

| Mode | Checked at import | Use |
|---|---|---|
| timestamp (default) | source's date (in seconds) and size | development only: breaks when a zip or a checkout changes dates |
| `CHECKED_HASH` | source's hash | the source ships beside it and may change |
| `UNCHECKED_HASH` | nothing | an immutable package, rebuilt whole |

- **`UNCHECKED_HASH` with an edited source runs the old code**, silently. Compile from an empty folder, never over the last one.
- **A `.pyc` belongs to one Python minor version.** Another one ignores it: with the source beside it, it recompiles in memory at each start; without it, `ImportError: bad magic number`. Compile with the version the app embeds, and keep the sources in the zip.
- `optimize=2` removes `assert` and docstrings: test the package as it ships, not the checkout.
- **A reproducible zip** needs a fixed date per entry, a sorted list, the same compression and hash-based `.pyc`. Prove it: build twice, compare the `sha256sum`.
- Tools with dependencies run by `uv run --script`, with the `.lock` beside the script committed. A `.venv` is per platform, like `node_modules`.
