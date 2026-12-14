# Tests

[Português](Testes.md) · **English**

`tests/` is a CMake project of its own: one Qt Test executable per `tst_<nome>.cpp`, built with the app sources it needs and a stub of `ThumbService` (`tests/stubs/`).

## Where they run

**In the cloud**, not on the phone (it's slow and heats up). The `Tests` workflow (`.github/workflows/tests.yml`) runs on pushes that touch `src/`, `tests/`, the QML (`MediaPlayer/`, `MediaControls/`, `Config/`), the `ports/owl/` port or the workflow itself, and builds with clang 23; by hand:

```sh
gh workflow run tests.yml --ref main
```

It also records on video, in an Xvfb, the gestures of the home-screen rail tests and the drawer header tests, and keeps the captures as an artifact.

On the phone, natively, from `tests/`:

```sh
cmake --preset termux && cmake --build --preset termux && ctest --preset termux
ctest --preset termux -R <nome>     # a single test
```

The tests' build lives in `build/build-tests/`. `tests/CMakePresets.json` only has the `termux` and `ci` presets: on the PC, use the cloud.

## UI tests

Every addition is also tested **through the UI**: the test loads the real QML, with the real C++ objects, and taps, holds and drags like the user, then checks the effect on the model and on what the QML shows.

- The base is `tests/ui/uiharness.{h,cpp}`: the window, `load()`, `find()` by `objectName`, `tap()`, `hold()`, `drag()`, `shot()`.
- A new test is `tst_ui_<nome>.cpp` with `add_ui_test(<nome>)` in `tests/CMakeLists.txt`.
- Dragging is `mousePress`, several `mouseMove`s past the threshold and `mouseRelease`: a single jump doesn't become a drag.
- Waiting for the UI is `QTRY_COMPARE`/`QTRY_VERIFY` or `QSignalSpy`, never a fixed `qWait`.
- Examples: `tst_ui_downloads.cpp`, `tst_ui_homerail.cpp`, `tst_ui_scriptbridge.cpp`.

## Other tests

- **TypeScript protocol:** `npm test` in `src/ts` (`node:test`). The `protocol` job in `Tests` checks the types, the tests, that `dist/` is what `tsc` generates and that the contract matches the userscript's.
- **Build checks** (`native maestro B -C`): strict pyright, `qmllint` (compiler category clean), `clangd --check`, `clang-tidy` and the Clang static analyzer.
