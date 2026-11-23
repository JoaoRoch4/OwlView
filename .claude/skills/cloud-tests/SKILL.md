---
name: cloud-tests
description: "Use when QtMediaPlayer's Tests workflow is red, cancelled or slow, when a Qt Test or screen test (tst_*.cpp, tst_ui_*.cpp) fails or won't compile in the cloud, when adding or changing a test before pushing, when the gestures recording or the protocol job misbehaves, or when reading which test failed in a run."
---

# Tests in the cloud

The user runs the tests in the cloud, never on the phone (slow, it heats
up). `tests/` is a CMake project of its own: one Qt Test executable per
`tests/tst_<name>.cpp` (`add_qt_test`), the screen tests `tst_ui_<name>.cpp`
(`add_ui_test`) loading the real QML and touching it through
`tests/ui/uiharness.{h,cpp}`. Presets `termux` and `ci` only. Dispatching,
watching and the caches in general: the `cloud-builds` skill.

## The workflow (`.github/workflows/tests.yml`)

- Starts on a push touching `src/`, `tests/`, the QML (`MediaPlayer/`, `MediaControls/`, `Config/`: the screen tests load it) or itself, or `gh workflow run tests.yml --ref main`.
- Job **`tests`**: Qt 6.12.1 desktop + clang 21, vcpkg, `cmake --preset ci` and the build in `build-tests/`, `ctest --preset ci` (step **Run**), then **The gestures on X11, recorded**: `tst_ui_homerail` and two `tst_ui_drawer` functions run on an Xvfb while ffmpeg films them, uploaded with the screen tests' pictures as artifact `ui-shots`.
- Job **`protocol`**: the TypeScript server (`src/ts`): types, `npm test`, `dist/` equal to what `tsc` makes, the contract equal to the userscript's.
- `timeout-minutes: 30` for the job; the gestures step has its own 10.

## Reading a red or cancelled run

1. `gh run view <id> --json jobs --jq '.jobs[]|.name+" "+.conclusion+": "+([.steps[]|select(.conclusion=="failure")|.name]|join(","))'` names the failed step.
2. **A `cancelled` run is not necessarily a cancel.** A job that hits its timeout ends `cancelled` too: read the annotations (`gh api repos/JoaoRoch4/qtmobilemedia/check-runs/<job id>/annotations`); "exceeded the maximum execution time" means something hung, and the real failure is in an earlier step.
3. The logs only come once the job ends (`gh run view <id> --log-failed`, or `gh api repos/JoaoRoch4/qtmobilemedia/actions/jobs/<job id>/logs`). Then:
   - **Build** failed: `grep -E "error:|FAILED:"` names the file and line.
   - **Run** failed: `grep -E "FAIL!|Loc:|Actual|Expected"` names the test function, the line and the values.
4. A build error in one test file stops every test: fix it first, then read the failures.

## A task is done only after a green run

A task that cites a test is done when a Tests run **of a commit that
includes it** ended `success` with that test in the Run step's output, not
when the test was written. Before moving anything to `done.md` or
`AutorDone.md`, check it. Tests built nothing from 2026-11-20 to 11-23
(a compile error, hidden as `cancelled`): everything marked done in those
days waits for the first green run.

## Before pushing a test

- `clang-format --dry-run --Werror` on it; no raw string literals in a `tst_*.cpp` (Termux's moc then finds no `Q_OBJECT` class).
- `QCOMPARE` takes the same type on both sides: compare a `qint64` with `qint64{-1}`, not `-1`.
- Const-correctness: `UiHarness::view()` and `QQuickWindow::grabWindow()` are not const, so a helper calling them can't be `const`.
- The container has no compile database for `tests/`: clangd's diagnostics there are noise. The cloud's Build step is the compiler.
- New logic comes with its test first, and a UI feature with a screen test that taps, holds and drags as the user (`tests/CLAUDE.md`).

## Known failures and their fixes

| Symptom | Cause | Fix |
|---|---|---|
| Every run `cancelled` after the job's whole timeout | the gestures step ran after a failed build, found no binary and waited on an ffmpeg a SIGINT never stopped | the step runs only `if: steps.build.outcome == 'success'`, skips a missing binary, stops ffmpeg with TERM, 10 min cap |
| `'this' argument … has type 'const UiHarness'` | a `const` helper calling a non-const harness method | drop the `const` |
| A shadow or blur test passes with nothing drawn, or reads the backdrop's colour everywhere | `QT_QPA_PLATFORM=offscreen` loads Qt Quick's **software** scene graph: no shader runs (RectangularShadow, MultiEffect draw nothing) | those tests run on xcb (`UI_GPU_PLATFORM`, the ci preset's `xcb` on the Run step's Xvfb) and `QSKIP` when `UiHarness::drawsShaders()` is false; judge a shader by its pixels, never by `isVisible` |
| A floating header is pinned and never hides | a list under a header floating over it rests at `contentY = -topMargin`; `IdleHide.follow()` from 0 read that as a scroll up | `follow()` clamps to the first row (`Math.max(0, …)`) |
| Configure rebuilds vcpkg every run (`Building curl…`) | the job never succeeds, so its caches never save; and its vcpkg isn't pinned to `.github/vcpkg-commit` like the others' | make the job green; pin the commit and save the vcpkg cache with `if: always()` (still open, 2026-11-23) |

## When a test fails

Find the test function and line, read the test and the code it covers,
and reproduce the reasoning before changing anything (the
`systematic-debugging` skill). A screen test failing on timing: wait with
`QTRY_COMPARE`/`QTRY_VERIFY`, never a fixed `qWait`. After the fix, push
and read the next run's result before saying it passes.

A shader's look (blur, shadow) is quickest to probe in a QML file of a
few lines, natively: Termux's `Xvfb`, `qml6` (Mesa llvmpipe, OpenGL) and
`import -window root`, run through `native` from a folder under `~` (the
container's Xvfb is invisible to Termux's `import`). Read pixels with
`magick <png> -format "%[pixel:p{x,y}]" info:`. `grabToImage` renders again
off-screen: don't judge a layered effect by it. The glass's blur was found
this way (2026-11-23): see `MediaPlayer/GlassSurface.qml`, its opaque base
and its `reach`.
