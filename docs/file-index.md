# File index

[Português](file-index.pt-BR.md) · **English**

Generated from `git ls-files`. Regenerate after adding or removing files.
This file and `docs/file-index.pt-BR.md` must be regenerated together.
Read `docs/AGENTS-QUICKSTART.md` first.

## .claude/
Claude Code settings and project skills (android-37, android-kotlin-jni, brainstorming, build-engineering, build-optimization, cloud-builds, cloud-tests, gradle, pc-build, typescript).

- `.claude/settings.json`
- `.claude/skills/android-37/SKILL.md`
- `.claude/skills/android-37/references/android-17.md`
- `.claude/skills/android-37/references/permissions.md`
- `.claude/skills/android-37/scripts/android37.py`
- `.claude/skills/android-kotlin-jni/SKILL.md`
- `.claude/skills/brainstorming/SKILL.md`
- `.claude/skills/brainstorming/builder-check-prompt.md`
- `.claude/skills/brainstorming/scripts/frame-template.html`
- `.claude/skills/brainstorming/scripts/helper.js`
- `.claude/skills/brainstorming/scripts/server.cjs`
- `.claude/skills/brainstorming/scripts/start-server.sh`
- `.claude/skills/brainstorming/scripts/stop-server.sh`
- `.claude/skills/brainstorming/visual-companion.md`
- `.claude/skills/build-engineering/SKILL.md`
- `.claude/skills/build-engineering/caches.md`
- `.claude/skills/build-engineering/languages.md`
- `.claude/skills/build-optimization/SKILL.md`
- `.claude/skills/cloud-builds/SKILL.md`
- `.claude/skills/cloud-tests/SKILL.md`
- `.claude/skills/gradle/SKILL.md`
- `.claude/skills/pc-build/SKILL.md`
- `.claude/skills/typescript/SKILL.md`

## .codex/

- `.codex/config.toml`

## .devcontainer/
GitHub Codespaces' dev container (its prebuild switched off on 2026-11-23).

- `.devcontainer/devcontainer.json`
- `.devcontainer/install-tools.sh`

## .github/
Workflows (build-apk, tests, tidy, x11, claude), apt package lists, CI helper scripts.

- `.github/android-studio.sh`
- `.github/apt-install.sh`
- `.github/apt/build-apk.txt`
- `.github/apt/claude-web.txt`
- `.github/apt/codeindex.txt`
- `.github/apt/tests.txt`
- `.github/apt/x11.txt`
- `.github/claude-web-setup.sh`
- `.github/copilot-instructions.md`
- `.github/copilot/settings.json`
- `.github/emulator/adb.sh`
- `.github/emulator/app.sh`
- `.github/emulator/arttrace.py`
- `.github/emulator/cube.sh`
- `.github/emulator/flashes.py`
- `.github/emulator/kotlin-perf.sh`
- `.github/emulator/lldb_stacks.py`
- `.github/emulator/lock.sh`
- `.github/emulator/run.sh`
- `.github/emulator/ui.py`
- `.github/llvm-apt.sh`
- `.github/ndk-llvm.sh`
- `.github/prune-caches.sh`
- `.github/qt-download.py`
- `.github/vcpkg-commit`
- `.github/vcpkg-downloads/README.md`
- `.github/vcpkg-downloads/fmt-backport-4813.patch`
- `.github/workflows/build-apk.yml`
- `.github/workflows/claude-code-review.yml`
- `.github/workflows/claude.yml`
- `.github/workflows/codeindex.yml`
- `.github/workflows/emulator.yml`
- `.github/workflows/tests.yml`
- `.github/workflows/tidy.yml`
- `.github/workflows/warm-caches.yml`
- `.github/workflows/web.yml`
- `.github/workflows/x11.yml`
- `.github/x11/media.sh`
- `.github/x11/run.sh`
- `.github/x11/tours/basic.sh`
- `.github/x11/tours/blur.setup.sh`
- `.github/x11/tours/blur.sh`
- `.github/x11/tours/endless.setup.sh`
- `.github/x11/tours/endless.sh`
- `.github/x11/tours/photo.sh`
- `.github/x11/tours/readme.setup.sh`
- `.github/x11/tours/readme.sh`
- `.github/x11/tours/topline.sh`
- `.github/x11/videocodec.sh`
- `.github/x11/wlinput.py`

## .idea/
CLion/IDE settings (only the shared ones; .gitignore keeps the rest local).

- `.idea/.gitignore`
- `.idea/codeStyles/Project.xml`
- `.idea/codeStyles/codeStyleConfig.xml`
- `.idea/editor.xml`
- `.idea/vcs.xml`

## .vscode/
VS Code settings.

- `.vscode/QtMediaPlayer.code-profile`
- `.vscode/extensions.json`
- `.vscode/settings.json`
- `.vscode/tasks.json`

## LICENSES/
License texts.

- `LICENSES/BSD-3-Clause.txt`
- `LICENSES/LGPL-2.1-only.txt`
- `LICENSES/LGPL-2.1-or-later.txt`
- `LICENSES/MIT.txt`

## android/
Gradle project (Kotlin DSL, `build.gradle.kts`), Kotlin sources (activity, foreground services, pickers; package and app `com.rocha.owlview`) and the launcher icon (`launcher/` renders its PNGs into `res*/`).

- `android/AndroidManifest.xml`
- `android/build.gradle.kts`
- `android/gallerydl/Makefile`
- `android/gallerydl/requirements.txt`
- `android/gradle.properties`
- `android/gradle/wrapper/gradle-wrapper.properties`
- `android/launcher/foreground.svg.in`
- `android/launcher/make_icons.py`
- `android/launcher/monochrome.svg.in`
- `android/res-debug/drawable-hdpi/ic_launcher_foreground.png`
- `android/res-debug/drawable-mdpi/ic_launcher_foreground.png`
- `android/res-debug/drawable-xhdpi/ic_launcher_foreground.png`
- `android/res-debug/drawable-xxhdpi/ic_launcher_foreground.png`
- `android/res-debug/drawable-xxxhdpi/ic_launcher_foreground.png`
- `android/res-reldbg/drawable-hdpi/ic_launcher_foreground.png`
- `android/res-reldbg/drawable-mdpi/ic_launcher_foreground.png`
- `android/res-reldbg/drawable-xhdpi/ic_launcher_foreground.png`
- `android/res-reldbg/drawable-xxhdpi/ic_launcher_foreground.png`
- `android/res-reldbg/drawable-xxxhdpi/ic_launcher_foreground.png`
- `android/res/drawable-hdpi/ic_launcher_foreground.png`
- `android/res/drawable-hdpi/ic_launcher_monochrome.png`
- `android/res/drawable-mdpi/ic_launcher_foreground.png`
- `android/res/drawable-mdpi/ic_launcher_monochrome.png`
- `android/res/drawable-xhdpi/ic_launcher_foreground.png`
- `android/res/drawable-xhdpi/ic_launcher_monochrome.png`
- `android/res/drawable-xxhdpi/ic_launcher_foreground.png`
- `android/res/drawable-xxhdpi/ic_launcher_monochrome.png`
- `android/res/drawable-xxxhdpi/ic_launcher_foreground.png`
- `android/res/drawable-xxxhdpi/ic_launcher_monochrome.png`
- `android/res/drawable/ic_tile_bridge.xml`
- `android/res/mipmap-anydpi/ic_launcher.xml`
- `android/res/values-pt-rBR/activities.xml`
- `android/res/values-pt-rBR/notices.xml`
- `android/res/values/activities.xml`
- `android/res/values/ic_launcher_background.xml`
- `android/res/values/notices.xml`
- `android/res/xml/locales_config.xml`
- `android/res/xml/shortcuts.xml`
- `android/settings.gradle`
- `android/src/com/rocha/owlview/AdbLink.kt`
- `android/src/com/rocha/owlview/AdbPairReceiver.kt`
- `android/src/com/rocha/owlview/AdbPairing.kt`
- `android/src/com/rocha/owlview/AdbPorts.kt`
- `android/src/com/rocha/owlview/AdbShell.kt`
- `android/src/com/rocha/owlview/AppAccess.kt`
- `android/src/com/rocha/owlview/AppExit.kt`
- `android/src/com/rocha/owlview/AppLocale.kt`
- `android/src/com/rocha/owlview/BridgeService.kt`
- `android/src/com/rocha/owlview/BridgeTile.kt`
- `android/src/com/rocha/owlview/DeviceInfo.kt`
- `android/src/com/rocha/owlview/DownloadService.kt`
- `android/src/com/rocha/owlview/ExternalVolumes.kt`
- `android/src/com/rocha/owlview/FullScreen.kt`
- `android/src/com/rocha/owlview/GalleryDl.kt`
- `android/src/com/rocha/owlview/HeifDecoder.kt`
- `android/src/com/rocha/owlview/MainThread.kt`
- `android/src/com/rocha/owlview/MediaScan.kt`
- `android/src/com/rocha/owlview/Notices.kt`
- `android/src/com/rocha/owlview/PictureInPicture.kt`
- `android/src/com/rocha/owlview/PlaybackService.kt`
- `android/src/com/rocha/owlview/PlayerActivity.kt`
- `android/src/com/rocha/owlview/ReduceService.kt`
- `android/src/com/rocha/owlview/RefreshRate.kt`
- `android/src/com/rocha/owlview/ScreenLight.kt`
- `android/src/com/rocha/owlview/ScreenLock.kt`
- `android/src/com/rocha/owlview/ShellReports.kt`
- `android/src/com/rocha/owlview/ShellService.kt`
- `android/src/com/rocha/owlview/ShizukuReports.kt`
- `android/src/com/rocha/owlview/Spake2.kt`
- `android/src/com/rocha/owlview/SystemReports.kt`
- `android/src/com/rocha/owlview/ThumbCacheService.kt`
- `android/src/com/rocha/owlview/TreePicker.kt`
- `android/src/com/rocha/owlview/YtDlpLines.kt`
- `android/src/org/qtproject/qt/android/QtCameraRoom.kt`

## buildmcp/
The build MCP server (owlview-build in .mcp.json): the build skills as tools; local builds are the maestro's.

- `buildmcp/README.md`
- `buildmcp/__init__.py`
- `buildmcp/ccache.py`
- `buildmcp/cloud.py`
- `buildmcp/knowledge.py`
- `buildmcp/localbuild.py`
- `buildmcp/phone.py`
- `buildmcp/repo.py`
- `buildmcp/server.py`
- `buildmcp/server.py.lock`
- `buildmcp/tests/__init__.py`
- `buildmcp/tests/smoke.py`
- `buildmcp/tests/test_ccache.py`
- `buildmcp/tests/test_cloud.py`
- `buildmcp/tests/test_knowledge.py`
- `buildmcp/tests/test_workflows.py`
- `buildmcp/workflows.py`

## cmake/
CMake helpers (unity blocks, clangd database, ...).

- `cmake/addresses.cmake`
- `cmake/appversion.cmake`
- `cmake/appversion_value.h.in`
- `cmake/clangd_database.py`
- `cmake/credits.cmake`
- `cmake/cubedemo.cmake`
- `cmake/emit_ast.py`
- `cmake/exports.map`
- `cmake/format.py`
- `cmake/gallerydl_zipapp.py`
- `cmake/jni_check.py`
- `cmake/nologmacros.cmake`
- `cmake/owl.cmake`
- `cmake/ownlibs/CMakeLists.txt`
- `cmake/pch_ffmpeg.h`
- `cmake/pch_std.h`
- `cmake/qmllint_check.py`
- `cmake/sourcedirs.cmake`
- `cmake/sqlitefts5.cmake`
- `cmake/threadsafety.cmake`
- `cmake/tidy.py`
- `cmake/unity.cmake`
- `cmake/unity_blocks.py`
- `cmake/ytdlp_zipapp.py`

## codeindex/
The code index (in progress): src/'s C++ read by Clang LibTooling 22 into SQLite, for owlview-docs to query; its own CMake project (preset termux).

- `codeindex/.clangd`
- `codeindex/CMakeLists.txt`
- `codeindex/CMakePresets.json`
- `codeindex/src/batch.h`
- `codeindex/src/batchqueue.h`
- `codeindex/src/compiledb.cpp`
- `codeindex/src/compiledb.h`
- `codeindex/src/hashing.cpp`
- `codeindex/src/hashing.h`
- `codeindex/src/indexer.cpp`
- `codeindex/src/indexer.h`
- `codeindex/src/main.cpp`
- `codeindex/src/managedthread.cpp`
- `codeindex/src/managedthread.h`
- `codeindex/src/memorybudget.cpp`
- `codeindex/src/memorybudget.h`
- `codeindex/src/memorymanagement.cpp`
- `codeindex/src/memorymanagement.h`
- `codeindex/src/metatypes.cpp`
- `codeindex/src/metatypes.h`
- `codeindex/src/parser.cpp`
- `codeindex/src/parser.h`
- `codeindex/src/records.h`
- `codeindex/src/signature.cpp`
- `codeindex/src/signature.h`
- `codeindex/src/sqlitestore.cpp`
- `codeindex/src/sqlitestore.h`
- `codeindex/src/store.h`
- `codeindex/src/version.cpp`
- `codeindex/src/version.h`
- `codeindex/tests/fixtures/compile_commands.yaml`
- `codeindex/tests/fixtures/metatypes.yaml`
- `codeindex/tests/fixtures/project/src/a.cpp`
- `codeindex/tests/fixtures/project/src/a.h`
- `codeindex/tests/fixtures/project/src/b.cpp`
- `codeindex/tests/fixtures/qt.h`
- `codeindex/tests/fixtures/src/desklamp.h`
- `codeindex/tests/fixtures/src/fwd.h`
- `codeindex/tests/fixtures/src/fwduse.cpp`
- `codeindex/tests/fixtures/src/home/homeitems.h`
- `codeindex/tests/fixtures/src/lamp.cpp`
- `codeindex/tests/fixtures/src/lamp.h`
- `codeindex/tests/print_args.cpp`
- `codeindex/tests/test_compiledb.cpp`
- `codeindex/tests/test_index.py`
- `codeindex/tests/test_metatypes.cpp`
- `codeindex/tests/test_parser.cpp`
- `codeindex/tests/test_smoke.cpp`
- `codeindex/tests/test_sqlitestore.cpp`
- `codeindex/tests/test_threads.cpp`
- `codeindex/vcpkg.json`

## docmcp/
The code documentation MCP server (owlview-docs in .mcp.json): src/'s C++ from the code index's database or Doxygen's XML (backend.py chooses), the QML modules, the Javadoc lint.

- `docmcp/README.md`
- `docmcp/__init__.py`
- `docmcp/backend.py`
- `docmcp/codeindex.py`
- `docmcp/doxygen.py`
- `docmcp/lint.py`
- `docmcp/model.py`
- `docmcp/qml.py`
- `docmcp/repo.py`
- `docmcp/server.py`
- `docmcp/server.py.lock`
- `docmcp/sqlindex.py`
- `docmcp/tests/__init__.py`
- `docmcp/tests/fixtures/index.sql`
- `docmcp/tests/fixtures/qml/Dimmer.qml`
- `docmcp/tests/fixtures/xml/classDesk.xml`
- `docmcp/tests/fixtures/xml/classLamp.xml`
- `docmcp/tests/smoke.py`
- `docmcp/tests/test_backend.py`
- `docmcp/tests/test_codeindex.py`
- `docmcp/tests/test_lint.py`
- `docmcp/tests/test_model.py`
- `docmcp/tests/test_qml.py`
- `docmcp/tests/test_sqlindex.py`

## docs/
Design specs, plans, handoffs, notes.

- `docs/AGENTS-QUICKSTART.md`
- `docs/AGENTS-QUICKSTART.pt-BR.md`
- `docs/adb.md`
- `docs/android-studio.md`
- `docs/android-studio.pt-BR.md`
- `docs/api/namespaces.dox`
- `docs/api/stats.dox`
- `docs/class-diagram.en.md`
- `docs/class-diagram.md`
- `docs/design.en.md`
- `docs/design.md`
- `docs/diagram/class-diagram.html`
- `docs/diagram/class-diagram.js`
- `docs/diagram/class-diagram.test.mjs`
- `docs/emulator.md`
- `docs/file-index.md`
- `docs/file-index.pt-BR.md`
- `docs/handoff/2026-10-20-handoff.md`
- `docs/handoff/2026-10-20-prompt.md`
- `docs/handoff/2026-10-23-todo/icons/picture-in-picture.svg`
- `docs/handoff/2026-10-23-todo/PROMPT.md`
- `docs/handoff/2026-10-23-todo/QtMediaPlayer.dc.html`
- `docs/handoff/2026-10-23-todo/README.md`
- `docs/handoff/2026-10-23-todo/_ds/industry-074b2d75-2dad-478a-a827-23cf917b84e9/_ds_bundle.js`
- `docs/handoff/2026-10-23-todo/_ds/industry-074b2d75-2dad-478a-a827-23cf917b84e9/styles.css`
- `docs/handoff/2026-10-23-todo/android-frame.jsx`
- `docs/handoff/2026-10-23-todo/icons/Add_file_Dark.svg`
- `docs/handoff/2026-10-23-todo/icons/Add_folder_Dark.svg`
- `docs/handoff/2026-10-23-todo/icons/Error.svg`
- `docs/handoff/2026-10-23-todo/icons/FullScreen_Icon_Dark.svg`
- `docs/handoff/2026-10-23-todo/icons/Info_Icon_Dark.svg`
- `docs/handoff/2026-10-23-todo/icons/Loop_Icon_Dark.svg`
- `docs/handoff/2026-10-23-todo/icons/Loop_Playlist.svg`
- `docs/handoff/2026-10-23-todo/icons/Menu_Icon_Dark.svg`
- `docs/handoff/2026-10-23-todo/icons/Movie_Icon_Dark.svg`
- `docs/handoff/2026-10-23-todo/icons/Music_Icon_Dark.svg`
- `docs/handoff/2026-10-23-todo/icons/Mute_Icon_Dark.svg`
- `docs/handoff/2026-10-23-todo/icons/Next_Icon_Dark.svg`
- `docs/handoff/2026-10-23-todo/icons/Play_Icon.svg`
- `docs/handoff/2026-10-23-todo/icons/Playlist_Active.svg`
- `docs/handoff/2026-10-23-todo/icons/Playlist_Icon_Dark.svg`
- `docs/handoff/2026-10-23-todo/icons/Previous_Icon_Dark.svg`
- `docs/handoff/2026-10-23-todo/icons/Rate_Icon_Dark.svg`
- `docs/handoff/2026-10-23-todo/icons/Shadow.png`
- `docs/handoff/2026-10-23-todo/icons/Shuffle_Active.svg`
- `docs/handoff/2026-10-23-todo/icons/Shuffle_Icon_Dark.svg`
- `docs/handoff/2026-10-23-todo/icons/Single_Loop.svg`
- `docs/handoff/2026-10-23-todo/icons/Sort_Icon_Dark.svg`
- `docs/handoff/2026-10-23-todo/icons/Stop_Icon.svg`
- `docs/handoff/2026-10-23-todo/icons/Trash_Icon_Dark.svg`
- `docs/handoff/2026-10-23-todo/icons/Volume_Icon_Dark.svg`
- `docs/handoff/2026-10-23-todo/icons/arrow-left.svg`
- `docs/handoff/2026-10-23-todo/icons/arrow-up.svg`
- `docs/handoff/2026-10-23-todo/icons/chevron-down.svg`
- `docs/handoff/2026-10-23-todo/icons/copy.svg`
- `docs/handoff/2026-10-23-todo/icons/cut.svg`
- `docs/handoff/2026-10-23-todo/icons/download.svg`
- `docs/handoff/2026-10-23-todo/icons/folder_closed.svg`
- `docs/handoff/2026-10-23-todo/icons/folder_open.svg`
- `docs/handoff/2026-10-23-todo/icons/grid-2x2.svg`
- `docs/handoff/2026-10-23-todo/icons/grid-3x3.svg`
- `docs/handoff/2026-10-23-todo/icons/house.svg`
- `docs/handoff/2026-10-23-todo/icons/link.svg`
- `docs/handoff/2026-10-23-todo/icons/list.svg`
- `docs/handoff/2026-10-23-todo/icons/paste.svg`
- `docs/handoff/2026-10-23-todo/icons/search.svg`
- `docs/handoff/2026-10-23-todo/icons/settings.svg`
- `docs/handoff/2026-10-23-todo/icons/shrink.svg`
- `docs/handoff/2026-10-23-todo/icons/square.svg`
- `docs/handoff/2026-10-23-todo/icons/x.svg`
- `docs/handoff/2026-10-23-todo/support.js`
- `docs/handoff/2026-11-18-servidor-do-script.md`
- `docs/handoff/2026-11-20-handoff.md`
- `docs/handoff/2026-11-20-transcricao.md`
- `docs/handoff/2026-12-08-janela-de-info.md`
- `docs/handoff/2026-12-08-janela-de-info/Audio.dc.html`
- `docs/handoff/2026-12-08-janela-de-info/File.dc.html`
- `docs/handoff/2026-12-08-janela-de-info/Image.dc.html`
- `docs/handoff/2026-12-08-janela-de-info/Main.dc.html`
- `docs/handoff/2026-12-08-janela-de-info/canvas.json`
- `docs/handoff/2026-12-20-leitor-de-tirinhas.md`
- `docs/handoff/2026-12-24-continuar-em-outra-conta.md`
- `docs/image-board-helper.en.md`
- `docs/image-board-helper.md`
- `docs/lldb.md`
- `docs/otimizacoes-2026-10-25.md`
- `docs/superpowers/plans/2026-10-20-pc-workflow-fase-a.md`
- `docs/superpowers/plans/2026-10-23-handoff-todo.md`
- `docs/superpowers/plans/2026-11-15-historico-online-playlists.md`
- `docs/superpowers/plans/2026-11-18-downloads-paralelos.md`
- `docs/superpowers/plans/2026-11-18-ponte-de-debug.md`
- `docs/superpowers/plans/2026-11-19-barra-da-home-escondida.md`
- `docs/superpowers/plans/2026-11-25-tags-do-imageboard.md`
- `docs/superpowers/plans/2026-11-30-indice-do-codigo-lista.md`
- `docs/superpowers/plans/2026-11-30-indice-do-codigo.md`
- `docs/superpowers/plans/2026-12-08-pesquisa-por-tags.md`
- `docs/superpowers/plans/2026-12-12-jpeg-png-proprios.md`
- `docs/superpowers/plans/2026-12-12-owl-port-e-serial.md`
- `docs/superpowers/plans/2026-12-14-janela-de-log.md`
- `docs/superpowers/plans/2026-12-27-priorizar-downloads.md`
- `docs/superpowers/specs/2026-10-19-pc-workflow-design.md`
- `docs/superpowers/specs/2026-10-19-pc-workflow-questionario.md`
- `docs/superpowers/specs/2026-11-15-historico-online-playlists-design.md`
- `docs/superpowers/specs/2026-11-17-buildinteractive-design.md`
- `docs/superpowers/specs/2026-11-17-fita-de-previa-design.md`
- `docs/superpowers/specs/2026-11-18-downloads-paralelos-design.md`
- `docs/superpowers/specs/2026-11-18-ponte-de-debug-design.md`
- `docs/superpowers/specs/2026-11-18-servidor-do-script-em-ts-design.md`
- `docs/superpowers/specs/2026-11-19-barra-da-home-escondida-design.md`
- `docs/superpowers/specs/2026-11-25-tags-do-imageboard-design.md`
- `docs/superpowers/specs/2026-11-30-indice-do-codigo-design.md`
- `docs/superpowers/specs/2026-12-08-pesquisa-por-tags-design.md`
- `docs/superpowers/specs/2026-12-08-tags-design.md`
- `docs/superpowers/specs/2026-12-09-janela-de-tags-design.md`
- `docs/superpowers/specs/2026-12-12-jpeg-png-proprios-design.md`
- `docs/superpowers/specs/2026-12-12-owl-metadados-e-serializacao-design.md`
- `docs/superpowers/specs/2026-12-14-janela-de-log-design.md`
- `docs/superpowers/specs/2026-12-24-estatisticas-do-video-design.md`
- `docs/superpowers/specs/2026-12-25-cubo-dawn-na-pagina-design.md`
- `docs/superpowers/specs/2026-12-27-priorizar-downloads-design.md`
- `docs/thread-safety.en.md`
- `docs/thread-safety.md`
- `docs/threads.md`
- `docs/transcricao-2026-11-14.md`
- `docs/transcricao-2026-11-17-18.md`
- `docs/voltar.md`
- `docs/wiki/Arquitetura-en.md`
- `docs/wiki/Arquitetura.md`
- `docs/wiki/Compilando-en.md`
- `docs/wiki/Compilando.md`
- `docs/wiki/Home-en.md`
- `docs/wiki/Home.md`
- `docs/wiki/Image-Board-Helper-en.md`
- `docs/wiki/Image-Board-Helper.md`
- `docs/wiki/Ponte-de-debug-en.md`
- `docs/wiki/Ponte-de-debug.md`
- `docs/wiki/Regras-de-codigo-en.md`
- `docs/wiki/Regras-de-codigo.md`
- `docs/wiki/Testes-en.md`
- `docs/wiki/Testes.md`
- `docs/wiki/_Sidebar.md`
- `docs/wiki/publish.sh`

## gradle/
Gradle wrapper.

- `gradle/gradle-daemon-jvm.properties`
- `gradle/wrapper/gradle-wrapper.jar`
- `gradle/wrapper/gradle-wrapper.properties`

## i18n/
Translations (pt_BR .ts).

- `i18n/qtmediaplayer_pt_BR.ts`

## ports/
vcpkg overlay ports (FFmpeg with mbedTLS; ktx with a strnstr that Android's FORTIFY accepts); only port files may live here.

- `ports/CLAUDE.md`
- `ports/exiv2/dependencies.diff`
- `ports/exiv2/portfile.cmake`
- `ports/exiv2/vcpkg.json`
- `ports/ffmpeg/0003-fix-windowsinclude.patch`
- `ports/ffmpeg/0004-dependencies.patch`
- `ports/ffmpeg/0005-fix-nasm.patch`
- `ports/ffmpeg/0007-fix-lib-naming.patch`
- `ports/ffmpeg/0013-define-WINVER.patch`
- `ports/ffmpeg/0024-fix-osx-host-c11.patch`
- `ports/ffmpeg/0040-ffmpeg-add-av_stream_get_first_dts-for-chromium.patch`
- `ports/ffmpeg/0045-use-prebuilt-bin2c.patch`
- `ports/ffmpeg/0046-fix-msvc-detection.patch`
- `ports/ffmpeg/0047-fix-msvc-utf8.patch`
- `ports/ffmpeg/0049-fix-twolame-pkgconfig.patch`
- `ports/ffmpeg/0050-fix-test-ld-absolute-lib-paths.patch`
- `ports/ffmpeg/0051-fix-msvc-undef-flags.patch`
- `ports/ffmpeg/0052-fix-disable-unstable-swscale-link.patch`
- `ports/ffmpeg/0060-swresample-output-tap.patch`
- `ports/ffmpeg/FindFFMPEG.cmake.in`
- `ports/ffmpeg/build.sh.in`
- `ports/ffmpeg/portfile.cmake`
- `ports/ffmpeg/usage`
- `ports/ffmpeg/vcpkg-cmake-wrapper.cmake`
- `ports/ffmpeg/vcpkg.json`
- `ports/ktx/0001-Use-vcpkg-zstd.patch`
- `ports/ktx/0003-mkversion.patch`
- `ports/ktx/0004-quirks.patch`
- `ports/ktx/0005-no-vendored-libs.patch`
- `ports/ktx/0006-fix-ios-install.patch`
- `ports/ktx/0007-strnstr-without-memchr.patch`
- `ports/ktx/ktxread-libtool.diff`
- `ports/ktx/portfile.cmake`
- `ports/ktx/vcpkg.json`
- `ports/libjxl/fix-dependencies.patch`
- `ports/libjxl/fix-jxl-static.diff`
- `ports/libjxl/fix-pkgconfig.diff`
- `ports/libjxl/portfile.cmake`
- `ports/libjxl/vcpkg.json`

## qml/config/
QML module `Config`: theme singleton (colors, sizes, icon names).

- `qml/config/CMakeLists.txt`
- `qml/config/Config.qml`

## qml/controls/
QML module `MediaControls`: playback bar (seek, rate, transport buttons).

- `qml/controls/BarButton.qml`
- `qml/controls/CMakeLists.txt`
- `qml/controls/ControlImages.qml`
- `qml/controls/CustomSlider.qml`
- `qml/controls/PlaybackControl.qml`
- `qml/controls/PlaybackRateControl.qml`
- `qml/controls/PlaybackSeekControl.qml`
- `qml/controls/ThumbBlur.qml`
- `qml/controls/icons/Add_file.svg`
- `qml/controls/icons/Add_folder.svg`
- `qml/controls/icons/Error.svg`
- `qml/controls/icons/Info_Icon.svg`
- `qml/controls/icons/Loop_Icon.svg`
- `qml/controls/icons/Menu_Icon.svg`
- `qml/controls/icons/Single_Loop.svg`
- `qml/controls/icons/Sort_Icon.svg`
- `qml/controls/icons/Trash_Icon.svg`
- `qml/controls/icons/bar/files.svg`
- `qml/controls/icons/bar/full-screen.svg`
- `qml/controls/icons/bar/next.svg`
- `qml/controls/icons/bar/pause.svg`
- `qml/controls/icons/bar/play.svg`
- `qml/controls/icons/bar/playlist.svg`
- `qml/controls/icons/bar/previous.svg`
- `qml/controls/icons/bar/repeat.svg`
- `qml/controls/icons/bar/repeat-1.svg`
- `qml/controls/icons/bar/shuffle.svg`

## qml/ui/
QML module `Ui` (was `MediaPlayer`), its files in folders by role; the module's CMakeLists.txt and the icons.

- `qml/ui/CMakeLists.txt`
- `qml/ui/icons/Default_CoverArt.svg`
- `qml/ui/icons/picture-in-picture.svg`
- `qml/ui/icons/Shadow.png`
- `qml/ui/icons/Shadow@2x.png`
- `qml/ui/icons/archive.svg`
- `qml/ui/icons/arrow-down-to-line.svg`
- `qml/ui/icons/arrow-left.svg`
- `qml/ui/icons/arrow-up-to-line.svg`
- `qml/ui/icons/arrow-up.svg`
- `qml/ui/icons/arrows-horizontal.svg`
- `qml/ui/icons/arrows-vertical.svg`
- `qml/ui/icons/aspect-ratio.svg`
- `qml/ui/icons/check.svg`
- `qml/ui/icons/checks.svg`
- `qml/ui/icons/chevron-down.svg`
- `qml/ui/icons/chevron-up.svg`
- `qml/ui/icons/columns-2.svg`
- `qml/ui/icons/copy.svg`
- `qml/ui/icons/cube.svg`
- `qml/ui/icons/cut.svg`
- `qml/ui/icons/diamond.svg`
- `qml/ui/icons/download.svg`
- `qml/ui/icons/drag-handle.svg`
- `qml/ui/icons/eye-off.svg`
- `qml/ui/icons/eye.svg`
- `qml/ui/icons/file_drawer.svg`
- `qml/ui/icons/folder_closed.svg`
- `qml/ui/icons/folder_open.svg`
- `qml/ui/icons/folders/airplane.svg`
- `qml/ui/icons/folders/alarm.svg`
- `qml/ui/icons/folders/android-logo.svg`
- `qml/ui/icons/folders/archive-box.svg`
- `qml/ui/icons/folders/bell.svg`
- `qml/ui/icons/folders/bluetooth.svg`
- `qml/ui/icons/folders/book-open.svg`
- `qml/ui/icons/folders/camera.svg`
- `qml/ui/icons/folders/device-mobile-camera.svg`
- `qml/ui/icons/folders/discord-logo.svg`
- `qml/ui/icons/folders/download-simple.svg`
- `qml/ui/icons/folders/facebook-logo.svg`
- `qml/ui/icons/folders/file-text.svg`
- `qml/ui/icons/folders/film-strip.svg`
- `qml/ui/icons/folders/game-controller.svg`
- `qml/ui/icons/folders/gif.svg`
- `qml/ui/icons/folders/headphones.svg`
- `qml/ui/icons/folders/heart.svg`
- `qml/ui/icons/folders/image.svg`
- `qml/ui/icons/folders/instagram-logo.svg`
- `qml/ui/icons/folders/messenger-logo.svg`
- `qml/ui/icons/folders/microphone.svg`
- `qml/ui/icons/folders/monitor-play.svg`
- `qml/ui/icons/folders/music-notes.svg`
- `qml/ui/icons/folders/palette.svg`
- `qml/ui/icons/folders/phone.svg`
- `qml/ui/icons/folders/pinterest-logo.svg`
- `qml/ui/icons/folders/reddit-logo.svg`
- `qml/ui/icons/folders/sticker.svg`
- `qml/ui/icons/folders/telegram-logo.svg`
- `qml/ui/icons/folders/tiktok-logo.svg`
- `qml/ui/icons/folders/trash.svg`
- `qml/ui/icons/folders/tree.svg`
- `qml/ui/icons/folders/twitter-logo.svg`
- `qml/ui/icons/folders/users.svg`
- `qml/ui/icons/folders/whatsapp-logo.svg`
- `qml/ui/icons/folders/youtube-logo.svg`
- `qml/ui/icons/glass-grain.svg`
- `qml/ui/icons/globe.svg`
- `qml/ui/icons/grid-2x2.svg`
- `qml/ui/icons/grid-3x3.svg`
- `qml/ui/icons/history.svg`
- `qml/ui/icons/house.svg`
- `qml/ui/icons/infinity.svg`
- `qml/ui/icons/info.svg`
- `qml/ui/icons/link.svg`
- `qml/ui/icons/list.svg`
- `qml/ui/icons/masonry.svg`
- `qml/ui/icons/moon.svg`
- `qml/ui/icons/more_vert.svg`
- `qml/ui/icons/paste.svg`
- `qml/ui/icons/pause.svg`
- `qml/ui/icons/play.svg`
- `qml/ui/icons/play_back.svg`
- `qml/ui/icons/playlist.svg`
- `qml/ui/icons/plus.svg`
- `qml/ui/icons/power.svg`
- `qml/ui/icons/pulse.svg`
- `qml/ui/icons/rotate-ccw.svg`
- `qml/ui/icons/search.svg`
- `qml/ui/icons/settings.svg`
- `qml/ui/icons/shrink.svg`
- `qml/ui/icons/smartphone.svg`
- `qml/ui/icons/speaker-high.svg`
- `qml/ui/icons/speaker-slash.svg`
- `qml/ui/icons/square.svg`
- `qml/ui/icons/star.svg`
- `qml/ui/icons/sun.svg`
- `qml/ui/icons/tag.svg`
- `qml/ui/icons/trash.svg`
- `qml/ui/icons/kinds/gif.svg`
- `qml/ui/icons/kinds/image.svg`
- `qml/ui/icons/kinds/video.svg`
- `qml/ui/icons/types/cone.svg`
- `qml/ui/icons/types/film.svg`
- `qml/ui/icons/types/gif.svg`
- `qml/ui/icons/types/ico.svg`
- `qml/ui/icons/types/later/7z.svg`
- `qml/ui/icons/types/later/ai.svg`
- `qml/ui/icons/types/later/bin.svg`
- `qml/ui/icons/types/later/c4d.svg`
- `qml/ui/icons/types/later/cdr.svg`
- `qml/ui/icons/types/later/css.svg`
- `qml/ui/icons/types/later/dll.svg`
- `qml/ui/icons/types/later/dwt.svg`
- `qml/ui/icons/types/later/epub.svg`
- `qml/ui/icons/types/later/html.svg`
- `qml/ui/icons/types/later/indd.svg`
- `qml/ui/icons/types/later/iso.svg`
- `qml/ui/icons/types/later/js.svg`
- `qml/ui/icons/types/later/m3u.svg`
- `qml/ui/icons/types/later/odt.svg`
- `qml/ui/icons/types/later/pr.svg`
- `qml/ui/icons/types/later/psd.svg`
- `qml/ui/icons/types/later/py.svg`
- `qml/ui/icons/types/later/rtf.svg`
- `qml/ui/icons/types/later/swf.svg`
- `qml/ui/icons/types/later/txt.svg`
- `qml/ui/icons/types/later/zip.svg`
- `qml/ui/icons/types/music.svg`
- `qml/ui/icons/types/picture.svg`
- `qml/ui/icons/types/png.svg`
- `qml/ui/icons/types/raw.svg`
- `qml/ui/icons/types/tiff.svg`
- `qml/ui/icons/types/vector.svg`
- `qml/ui/icons/types/video.svg`
- `qml/ui/icons/types/wave.svg`
- `qml/ui/icons/x.svg`

## qml/ui/app/
The window (Main.qml), the hub (UiMain.qml), Back, notices and popups.

- `qml/ui/app/BackScope.qml`
- `qml/ui/app/EdgeDrag.qml`
- `qml/ui/app/EdgePulls.qml`
- `qml/ui/app/ErrorPopup.qml`
- `qml/ui/app/FileNames.qml`
- `qml/ui/app/Images.qml`
- `qml/ui/app/LinkChoice.qml`
- `qml/ui/app/Main.qml`
- `qml/ui/app/ReducePrompt.qml`
- `qml/ui/app/RestartButton.qml`
- `qml/ui/app/StatusNotice.qml`
- `qml/ui/app/Toast.qml`
- `qml/ui/app/SelectionBar.qml`
- `qml/ui/app/TopCorner.qml`
- `qml/ui/app/UiMain.qml`
- `qml/ui/app/UrlPopup.qml`

## qml/ui/drawers/
The drawers (playlist, files, downloads) and their lists and tiles.

- `qml/ui/drawers/DownloadFolders.qml`
- `qml/ui/drawers/DownloadsView.qml`
- `qml/ui/drawers/FileBrowserPanel.qml`
- `qml/ui/drawers/FileIcon.qml`
- `qml/ui/drawers/FolderRow.qml`
- `qml/ui/drawers/ItemActions.qml`
- `qml/ui/drawers/MediaDrawer.qml`
- `qml/ui/drawers/MediaLine.qml`
- `qml/ui/drawers/MediaTile.qml`
- `qml/ui/drawers/NewBadge.qml`
- `qml/ui/drawers/PlaylistInfo.qml`
- `qml/ui/drawers/PlaylistTabs.qml`
- `qml/ui/drawers/PlaylistsDialog.qml`
- `qml/ui/drawers/ReductionsView.qml`
- `qml/ui/drawers/RenameDialog.qml`
- `qml/ui/drawers/SceneThumbnail.qml`
- `qml/ui/drawers/TileView.qml`
- `qml/ui/drawers/ViewButton.qml`
- `qml/ui/drawers/ViewMenu.qml`

## qml/ui/home/
The home screen: tabs, masonry, folders, playlists, rail.

- `qml/ui/home/FeedNav.qml`
- `qml/ui/home/HomeBrowseRow.qml`
- `qml/ui/home/HomeFolders.qml`
- `qml/ui/home/HomeForYou.qml`
- `qml/ui/home/HomeGrid.qml`
- `qml/ui/home/HomeLine.qml`
- `qml/ui/home/HomeListBar.qml`
- `qml/ui/home/HomeMasonry.qml`
- `qml/ui/home/HomeMasonryTile.qml`
- `qml/ui/home/HomeMediaView.qml`
- `qml/ui/home/HomePlaylists.qml`
- `qml/ui/home/HomeRail.qml`
- `qml/ui/home/HomeRow.qml`
- `qml/ui/home/HomeScreen.qml`
- `qml/ui/home/HomeSortMenu.qml`
- `qml/ui/home/HomeTile.qml`
- `qml/ui/home/HomeTileMenu.qml`
- `qml/ui/home/HomeTools.qml`
- `qml/ui/home/RailShade.qml`
- `qml/ui/home/RailSwipe.qml`

## qml/ui/look/
How things look: glass, shades, shadows, light.

- `qml/ui/look/BarShadow.qml`
- `qml/ui/look/EasedShade.qml`
- `qml/ui/look/EdgeGlow.qml`
- `qml/ui/look/EqualizerBars.qml`
- `qml/ui/look/GlassSurface.qml`
- `qml/ui/look/GroundLight.qml`
- `qml/ui/look/ShadowCast.qml`

## qml/ui/player/
The video stage, the playback controls and the gestures over it.

- `qml/ui/player/AspectMenu.qml`
- `qml/ui/player/BlurVeil.qml`
- `qml/ui/player/ComicView.qml`
- `qml/ui/player/ControlsSurface.qml`
- `qml/ui/player/FullScreenFillChoice.qml`
- `qml/ui/player/IdleHide.qml`
- `qml/ui/player/MovingPicture.qml`
- `qml/ui/player/OpenPrompt.qml`
- `qml/ui/player/PinchZoom.qml`
- `qml/ui/player/PlayerControls.qml`
- `qml/ui/player/PlayerMenuBar.qml`
- `qml/ui/player/PointerWake.qml`
- `qml/ui/player/Preloader.qml`
- `qml/ui/player/RateMenu.qml`
- `qml/ui/player/ReturnButton.qml`
- `qml/ui/player/StageCover.qml`
- `qml/ui/player/StripPages.qml`
- `qml/ui/player/StagePicture.qml`
- `qml/ui/player/StatsPanel.qml`
- `qml/ui/player/VectorPicture.qml`
- `qml/ui/player/VideoGestures.qml`
- `qml/ui/player/VideoStage.qml`

## qml/ui/settings/
The settings panel and its pages.

- `qml/ui/settings/AccessSettings.qml`
- `qml/ui/settings/AppReset.qml`
- `qml/ui/settings/AppearanceSettings.qml`
- `qml/ui/settings/CreditGroup.qml`
- `qml/ui/settings/CreditsSettings.qml`
- `qml/ui/settings/FreeMemory.qml`
- `qml/ui/settings/LanguageSettings.qml`
- `qml/ui/settings/LogSettings.qml`
- `qml/ui/settings/ScriptBridgeSettings.qml`
- `qml/ui/settings/SectionLabel.qml`
- `qml/ui/settings/SettingsChoice.qml`
- `qml/ui/settings/SettingsOption.qml`
- `qml/ui/settings/SettingsPanel.qml`
- `qml/ui/settings/SettingsToggle.qml`
- `qml/ui/settings/TagScanSettings.qml`
- `qml/ui/settings/SoundBoost.qml`
- `qml/ui/settings/ThumbCacheDialog.qml`
- `qml/ui/settings/ThumbSettings.qml`

## qml/ui/widgets/
Shared pieces: dialogs, buttons, tabs, fields, text, menus.

- `qml/ui/widgets/AppDialog.qml`
- `qml/ui/widgets/CircleButton.qml`
- `qml/ui/widgets/ConfirmDialog.qml`
- `qml/ui/widgets/DialogButton.qml`
- `qml/ui/widgets/DrawnText.qml`
- `qml/ui/widgets/HeaderButton.qml`
- `qml/ui/widgets/Icon.qml`
- `qml/ui/widgets/IconTabs.qml`
- `qml/ui/widgets/KindBadge.qml`
- `qml/ui/widgets/ListScrollBar.qml`
- `qml/ui/widgets/OnScreenImage.qml`
- `qml/ui/widgets/OutlinedField.qml`
- `qml/ui/widgets/PickBox.qml`
- `qml/ui/widgets/ResolutionBadge.qml`
- `qml/ui/widgets/ScrollEnds.qml`
- `qml/ui/widgets/ScrollGoal.qml`
- `qml/ui/widgets/ScrollTop.qml`
- `qml/ui/widgets/SearchBox.qml`
- `qml/ui/widgets/ShadowedIcon.qml`
- `qml/ui/widgets/SlidingPanel.qml`
- `qml/ui/widgets/SmoothMenu.qml`
- `qml/ui/widgets/TextTabs.qml`
- `qml/ui/widgets/TopRest.qml`

## qml/ui/windows/
Info, tags and log windows.

- `qml/ui/windows/BridgeLogWindow.qml`
- `qml/ui/windows/CubeWindow.qml`
- `qml/ui/windows/InfoWindow.qml`
- `qml/ui/windows/LogView.qml`
- `qml/ui/windows/LogWindow.qml`
- `qml/ui/windows/TabWindow.qml`
- `qml/ui/windows/TagSuggestionList.qml`
- `qml/ui/windows/TagWindow.qml`

## scripts/
The hello3d MCP (`.mcp.json`): its command, the headless Chrome that photographs its page, its test client and the flow (hello3d.md).

- `scripts/hello3d-client.mjs`
- `scripts/hello3d-mcp.sh`
- `scripts/hello3d.md`
- `scripts/package-lock.json`
- `scripts/package.json`
- `scripts/view.mjs`

## src/
C++ core, one .h/.cpp pair per class, in folders by role (each folder an include directory, cmake/sourcedirs.cmake; header names unique across them).

- `src/CLAUDE.md`
- `src/main.cpp`

### src/core/
The app's own utilities: every address (addresses.h, and one header per subject beside it), settings (Preferences), StateFile, the log, the version, the command line, natural order, the lock clang's thread-safety analysis knows (threadsafety.h); the names main.cpp uses (owl.h).

- `addresses` {h}
- `appversion` {cpp, h}
- `creditlinks` {h}
- `deviceinfo` {cpp, h}
- `devoptions` {cpp, h}
- `enumor` {h}
- `localaddress` {cpp, h}
- `logexport` {cpp, h}
- `logfile` {cpp, h}
- `loopbeat` {cpp, h}
- `memorydump` {cpp, h}
- `modalthread` {cpp, h}
- `owl` {h}
- `pathaddresses` {h}
- `preferences` {cpp, h}
- `processor` {cpp, h}
- `qtreflect` {h}
- `resourceaddresses` {h}
- `serveraddresses` {h}
- `settingswriter` {cpp, h}
- `statecodec` {h}
- `statefile` {cpp, h}
- `threadpriority` {h}
- `threadsafety` {h}
- `threadwatch` {cpp, h}
- `webaddresses` {h}

### src/core/applog/
The app's log, on owl-stl's owl::external::qt::log, with no macros: AppLog (this run's file and the ring the log window and /debug/log read as its sinks, Qt's own messages through the bridge), the categories, and the templates the code logs through (applogcalls.h).

- `applog` {cpp, h}
- `applogcalls` {h}
- `categories` {h}
- `ringfeed` {h}

### src/core/commands/
The app's commands (AppCommands): one table that the log window's box, the debug bridge and the agents run, with a reply in text or JSON.

- `appcommands` {cpp, h}

### src/media/playback/
What plays: PlayerSession, the video's aspect, frame pacing, the screen's rate, the info tab's sections.

- `boostlimiter` {cpp, h}
- `buffergate` {cpp, h}
- `framepacing` {cpp, h}
- `imageinfo` {cpp, h}
- `mediainfo` {cpp, h}
- `neighbours` {cpp, h}
- `playerrest` {cpp, h}
- `playersession` {cpp, h}
- `screenrate` {cpp, h}
- `soundboost` {cpp, h}
- `stagestrip` {cpp, h}
- `stillpicture` {cpp, h}
- `streambuffer` {cpp, h}
- `videoaspect` {cpp, h}
- `videocover` {cpp, h}

### src/media/info/
The one info window on owl-stl's owl::fileinfo: the reader (InfoReader, off the GUI thread), the page it lays out (InfoPage) and pageOf(), which words what a window model shows.

- `infopage` {h}
- `inforeader` {cpp, h}
- `infowriter` {cpp, h}

### src/media/images/
Pictures on screen decoded by owl::image: the animated one (AnimatedPicture), playing in a tile, and a long picture's blocks of 256 rows (StripReader).

- `animatedpicture` {cpp, h}
- `stripreader` {cpp, h}

### src/media/formats/
The image format plugins (AVIF, JPEG XL, RAW, HEIF) and what a file is (MediaKind).

- `avif` {json}
- `avifhandler` {cpp, h}
- `fileicons` {cpp, h}
- `foldericons` {cpp, h}
- `heif` {json}
- `heifhandler` {cpp, h}
- `jxl` {json}
- `jxlhandler` {cpp, h}
- `mediakind` {cpp, h}
- `raw` {json}
- `rawformats` {h}
- `resolutionname` {h}
- `rawhandler` {cpp, h}

### src/media/stats/
The live statistics over the video: its frames drawn and lost, the GPU's time, what the app and the phone use, and the GLES graph.

- `framegraph` {cpp, frag.gles, h, vert.gles}
- `framestats` {cpp, h}
- `gputimer` {cpp, h}
- `usage` {cpp, h}
- `videostats` {cpp, h}

### src/media/thumbs/
Thumbnails and previews: ThumbService and its queue and pages, frames of a video, the scene and seek previews.

- `astc4x4.comp.gles`
- `compressedtexture` {cpp, h}
- `framegrabber` {cpp, h}
- `holdplaces` {h}
- `gpuastc` {cpp, h}
- `gpuformats` {cpp, h}
- `halve.comp.gles`
- `liftedframes` {cpp, h}
- `previewrub` {cpp, h}
- `scenepreview` {cpp, h}
- `scrubplace` {h}
- `seekpreview` {cpp, h}
- `sidereader` {h}
- `softframes` {cpp, h}
- `thumbcache` {cpp, h}
- `thumbnailer` {cpp, h}
- `thumbpages` {cpp, h}
- `thumbprobe` {h}
- `thumbqueue` {h}
- `thumbservice` {cpp, h}

### src/library/
What the user keeps: the lists the drawer shows, the history, the online list; the media, playlists, posts and Home in their subfolders.

- `entryorder` {cpp, h}
- `historylist` {cpp, h}
- `medialist` {cpp, h}
- `medialists` {cpp, h}
- `onlinelist` {cpp, h}
- `reorderable` {h}
- `seedlists` {cpp, h}
- `seendata` {h}

### src/library/database/
What one medium is and where the app finds it: the entry, the database, the phone's index, the device's list.

- `devicelist` {cpp, h}
- `filetags` {cpp, h}
- `mediadb` {cpp, h}
- `mediaentry` {cpp, h}
- `mediaindex` {cpp, h}
- `sqlrow` {h}
- `tagcache` {cpp, h}
- `tagentry` {h}

### src/library/playlist/
The playlists and the queue that plays: each playlist, the library of them, the search, .m3u8 files.

- `m3ufile` {cpp, h}
- `playlistdata` {h}
- `playlistlibrary` {cpp, h}
- `playlistmodel` {cpp, h}
- `playlistsearch` {cpp, h}
- `playqueue` {cpp, h}
- `snapshotqueue` {cpp, h}

### src/library/post/
Image boards' posts: their tags, imported and kept inside the files.

- `gifxmp` {cpp, h}
- `postimport` {cpp, h}
- `postname` {cpp, h}
- `posttags` {cpp, h}
- `tagfile` {cpp, h}

### src/library/home/
The Home screen's lists and the positions it resumes from.

- `homefeed` {cpp, h}
- `homeitems` {h}
- `homestream` {cpp, h}
- `homeviewmodes` {cpp, h}
- `positionbook` {cpp, h}

### src/library/search/
The search by title and tags in media.db: the query, the points, the suggestions, the recent and favourite searches.

- `savedsearches` {cpp, h}
- `searchquery` {cpp, h}
- `searchscore` {cpp, h}
- `searchservice` {cpp, h}
- `tagbrowser` {cpp, h}
- `tagscope` {cpp, h}
- `tagsuggestions` {cpp, h}

### src/storage/
The file system: the file browser and its actions, folders, Android's document trees, where lists stood.

- `documents` {cpp, h}
- `fileactions` {cpp, h}
- `filebrowser` {cpp, h}
- `foldermedia` {cpp, h}
- `folderpicker` {cpp, h}
- `selection` {cpp, h}
- `treepath` {cpp, h}
- `viewtops` {cpp, h}
- `volumes` {cpp, h}

### src/jobs/
Long work in the background: DownloadManager, ReduceManager.

- `downloadmanager` {cpp, h}
- `reducemanager` {cpp, h}
- `tagscan` {cpp, h}
- `tagwalk` {cpp, h}

### src/connection/web/
The web: yt-dlp, libcurl fetches, certificates.

- `byteranges` {cpp, h}
- `curlcerts` {cpp, h}
- `filefetch` {cpp, h}
- `imagefetch` {cpp, h}
- `mp4pair` {cpp, h}
- `streamfetch` {cpp, h}
- `streampair` {cpp, h}
- `ytdlp` {cpp, h}
- `ytdlpattempts` {cpp, h}

### src/connection/link/
Links: what one is, its name, the prompt, resolving it.

- `linkanswer` {cpp, h}
- `linkkinds` {cpp, h}
- `listpages` {cpp, h}
- `linkname` {cpp, h}
- `linkprompt` {cpp, h}
- `linkresolver` {cpp, h}

### src/connection/gallery/
gallery-dl and the image boards' logins.

- `boardlogins` {cpp, h}
- `gallerydl` {cpp, h}
- `tagapi` {cpp, h}

### src/connection/bridge/
The app's local server: the Image Board Helper's bridge and the debug bridge.

- `appline` {cpp, h}
- `bridgeapp` {cpp, h}
- `bridgehost` {cpp, h}
- `bridgeserver` {cpp, h}
- `debugbridge` {cpp, h}
- `knownposts` {cpp, h}
- `logstream` {cpp, h}
- `protocolapp` {cpp, h}
- `scriptbridge` {cpp, h}
- `systemreports` {cpp, h}

### src/presentation/sounds/
`libsounds.a`: the app's sounds, Opus files decoded by libopus.

- `CMakeLists.txt`
- `README.md`
- `advance/juniorsoundays.opus`
- `back/arnav-geddada.opus`
- `click/denielcz.opus`
- `{converted,downloaded,failed,menu,removed,start,switch-off,switch-on}/.gitkeep`
- `loudness` {cpp, h}
- `opusfile` {cpp, h}
- `sounds` {cpp, h}

### src/presentation/style/
How things look: Draw and its kinds, DrawText, the windows, light and shade, colours, motion.

- `animations` {cpp, h}
- `colors` {cpp, h}
- `draw` {cpp, h}
- `drawtext` {cpp, h}
- `drawwindows` {cpp, h}
- `icons` {cpp, h}
- `lamp` {cpp, h}
- `render` {cpp, h}
- `staticvalues` {h}
- `textvalues` {h}


### src/presentation/demo/
The OpenGL ES demo held open in the technical info: the cube and its confetti, a place's light from its HDRI, and their drawing.

- `cubeview` {cpp, h}
- `cubeworld` {cpp, h}
- `environment` {cpp, h}
- `shaders/`: `cube_world.glsl`, `cube_ground`, `cube_piece`, `cube_cube`, `cube_shadow` {vert.gles, frag.gles}, `cube_glass.frag.gles`
- `textures/`: `README.md`, `make_hdr.py`, `simons_town_rocks.hdr`, `golden_bay.hdr`, `rock_color.jpg`, `rock_normal.jpg`, `rock_arm.jpg`
### src/presentation/logwindow/
The log window's list (LogModel): the ring's lines in batches, filtered by level, text and category, the typed commands' history.

- `logmodel` {cpp, h}
### src/presentation/ui/
The screen's state: tabs, Back, layouts, hit tests, panels' info, the keyboard and clipboard, translation.

- `appinfo` {cpp, h}
- `apptranslator` {cpp, h}
- `backstack` {cpp, h}
- `clipboard` {cpp, h}
- `credits` {cpp, h}
- `emojinames` {cpp, h}
- `emoji/`: `make_emoji.py`, `owl-emoji.ttf`
- `headerrow` {cpp, h}
- `hittest` {cpp, h}
- `info` {cpp, h}
- `inforows` {h}
- `justify` {cpp, h}
- `keyboard` {cpp, h}
- `masonrylayout` {cpp, h}
- `memorycare` {cpp, h}
- `tabs` {cpp, h}
- `tilelayout` {cpp, h}
- `tileviewmodes` {cpp, h}
- `timetext` {cpp, h}
- `uisounds` {cpp, h}
- `viewmodes` {cpp, h}
### src/presentation/ui/licences/
The licence texts the Credits page shows for what vcpkg does not bring (cmake/credits.cmake).

- `src/presentation/ui/licences/apache-2.0.txt`
- `src/presentation/ui/licences/certifi.txt`
- `src/presentation/ui/licences/charset-normalizer.txt`
- `src/presentation/ui/licences/gpl-2.0.txt`
- `src/presentation/ui/licences/gpl-3.0.txt`
- `src/presentation/ui/licences/idna.txt`
- `src/presentation/ui/licences/lgpl-3.0.txt`
- `src/presentation/ui/licences/phosphor.txt`
- `src/presentation/ui/licences/pycryptodome.txt`
- `src/presentation/ui/licences/python.txt`
- `src/presentation/ui/licences/qt-example.txt`
- `src/presentation/ui/licences/quickjs.txt`
- `src/presentation/ui/licences/shizuku-api.txt`
- `src/presentation/ui/licences/urllib3.txt`
- `src/presentation/ui/licences/xz-java.txt`
- `src/presentation/ui/licences/yt-dlp.txt`
### src/android/
Android alone: the JNI calls; the app, the screen and the notifications in their subfolders.

- `jnicall` {h}

### src/android/app/
The app on Android: its accesses, its language, Open with, closing it.

- `appaccess` {cpp, h}
- `appexit` {cpp, h}
- `applocale` {cpp, h}
- `bridgetile` {cpp, h}
- `logcat` {cpp, h}
- `mainthread` {cpp, h}
- `openwith` {cpp, h}
- `screenlock` {cpp, h}

### src/android/ffmpeg/
The program yt-dlp runs as its ffmpeg and ffprobe: it starts FFmpeg's own on the player's libraries.

- `ffmpeglauncher` {cpp}

### src/android/screen/
The screen and touch: frame rate hints, immersive mode, system gestures, haptics.

- `framehint` {cpp, h}
- `camerahole` {cpp, h}
- `haptics` {cpp, h}
- `immersive` {cpp, h}
- `pictureinpicture` {cpp, h}
- `screenbrightness` {cpp, h}
- `systemgestures` {cpp, h}

### src/android/notify/
Android's notifications: the media notification and the others.

- `medianotification` {cpp, h}
- `notifications` {cpp, h}

## src/reduce/
VideoReducer engine (MIT, snake_case): converts heavy videos to 1080p H.264 through MediaCodec.

- `src/reduce/audio.cpp`
- `src/reduce/audio.hpp`
- `src/reduce/av.cpp`
- `src/reduce/av.hpp`
- `src/reduce/decode.cpp`
- `src/reduce/decode.hpp`
- `src/reduce/deinterlace.cpp`
- `src/reduce/deinterlace.hpp`
- `src/reduce/encode_mediacodec.cpp`
- `src/reduce/encode_mediacodec.hpp`
- `src/reduce/input.cpp`
- `src/reduce/input.hpp`
- `src/reduce/mux.cpp`
- `src/reduce/mux.hpp`
- `src/reduce/pipeline.cpp`
- `src/reduce/pipeline.hpp`
- `src/reduce/policy.cpp`
- `src/reduce/policy.hpp`
- `src/reduce/probe.cpp`
- `src/reduce/probe.hpp`
- `src/reduce/progress.cpp`
- `src/reduce/progress.hpp`
- `src/reduce/queue.hpp`
- `src/reduce/scale.cpp`
- `src/reduce/scale.hpp`
- `src/reduce/scenecut.cpp`
- `src/reduce/scenecut.hpp`

## src/ts/
TypeScript protocol for the Image Board Helper server and debug bridge; dist/ is committed.

- `src/ts/app.d.ts`
- `src/ts/bridge.mts`
- `src/ts/bridge.test.mts`
- `src/ts/contract.d.ts`
- `src/ts/debug.mts`
- `src/ts/debug.test.mts`
- `src/ts/dist/bridge.mjs`
- `src/ts/dist/debug.mjs`
- `src/ts/package-lock.json`
- `src/ts/package.json`
- `src/ts/tsconfig.build.json`
- `src/ts/tsconfig.json`

## tests/
Separate CMake project: one Qt Test per tst_<name>.cpp; tst_ui_* test the screen through uiharness.

- `tests/CLAUDE.md`
- `tests/CMakeLists.txt`
- `tests/CMakePresets.json`
- `tests/data/gallerydl/fake-gallery-dl.py`
- `tests/data/posttags/gelbooru.json`
- `tests/data/posttags/rule34.json`
- `tests/data/posttags/safebooru.json`
- `tests/data/tags/sample.avif`
- `tests/data/tags/sample.gif`
- `tests/data/tags/sample.jpg`
- `tests/data/tags/sample.mp4`
- `tests/data/tags/sample.png`
- `tests/data/tags/sample.tiff`
- `tests/data/tags/sample.webm`
- `tests/data/tags/sample.webp`
- `tests/data/video/av1-turned.mp4`
- `tests/data/video/av1.mp4`
- `tests/fakeytdlp.h`
- `tests/httpstub.h`
- `tests/tst_animations.cpp`
- `tests/tst_appaccess.cpp`
- `tests/tst_appexit.cpp`
- `tests/tst_appinfo.cpp`
- `tests/tst_appcommands.cpp`
- `tests/tst_applog.cpp`
- `tests/tst_appversion.cpp`
- `tests/tst_backstack.cpp`
- `tests/tst_boostlimiter.cpp`
- `tests/tst_boardlogins.cpp`
- `tests/tst_buffergate.cpp`
- `tests/tst_byteranges.cpp`
- `tests/tst_colors.cpp`
- `tests/tst_cubeworld.cpp`
- `tests/tst_debugbridge.cpp`
- `tests/tst_devicelist.cpp`
- `tests/tst_deviceinfo.cpp`
- `tests/tst_devoptions.cpp`
- `tests/tst_downloadmanager.cpp`
- `tests/tst_draw.cpp`
- `tests/tst_drawtext.cpp`
- `tests/tst_emojinames.cpp`
- `tests/tst_enumor.cpp`
- `tests/tst_environment.cpp`
- `tests/tst_filebrowser.cpp`
- `tests/tst_filefetch.cpp`
- `tests/tst_fileicons.cpp`
- `tests/tst_foldericons.cpp`
- `tests/tst_fileinfoimage.cpp`
- `tests/tst_fileinfokind.cpp`
- `tests/tst_fileinfolibraries.cpp`
- `tests/tst_fileinfomodel.cpp`
- `tests/tst_fileinfopresent.cpp`
- `tests/tst_fileinfotags.cpp`
- `tests/tst_fileinfovideo.cpp`
- `tests/tst_foldermedia.cpp`
- `tests/tst_framepacing.cpp`
- `tests/tst_framestats.cpp`
- `tests/tst_gallerydl.cpp`
- `tests/tst_gallerydl_zipapp.py`
- `tests/tst_gifxmp.cpp`
- `tests/tst_gpuastc.cpp`
- `tests/tst_gputexture.cpp`
- `tests/tst_hdelegate.cpp`
- `tests/tst_headerrow.cpp`
- `tests/tst_historylist.cpp`
- `tests/tst_holdplaces.cpp`
- `tests/tst_homefeed.cpp`
- `tests/tst_homestream.cpp`
- `tests/tst_icons.cpp`
- `tests/tst_imageinfo.cpp`
- `tests/tst_infopage.cpp`
- `tests/tst_inforeader.cpp`
- `tests/tst_lamp.cpp`
- `tests/tst_linkanswer.cpp`
- `tests/tst_linkkinds.cpp`
- `tests/tst_linkname.cpp`
- `tests/tst_linkprompt.cpp`
- `tests/tst_localaddress.cpp`
- `tests/tst_logcat.cpp`
- `tests/tst_logexport.cpp`
- `tests/tst_logfile.cpp`
- `tests/tst_logmodel.cpp`
- `tests/tst_logstream.cpp`
- `tests/tst_modalthread.cpp`
- `tests/tst_mp4pair.cpp`
- `tests/tst_owlsync.cpp`
- `tests/tst_owlwatchdog.cpp`
- `tests/tst_phone_shell.py`
- `tests/tst_pictureinpicture.cpp`
- `tests/tst_qml_visible.py`
- `tests/tst_reduceframes.cpp`
- `tests/tst_seekpreview.cpp`
- `tests/tst_selection.cpp`
- `tests/tst_stagestrip.cpp`
- `tests/tst_streambuffer.cpp`
- `tests/tst_streamfetch.cpp`
- `tests/tst_threadwatch.cpp`
- `tests/tst_loopbeat.cpp`
- `tests/tst_thumbcache.cpp`
- `tests/tst_ui_accesssettings.cpp`
- `tests/tst_ui_credits.cpp`
- `tests/tst_ui_cube.cpp`
- `tests/tst_ui_fileicons.cpp`
- `tests/tst_ui_foldericons.cpp`
- `tests/tst_ui_modal.cpp`
- `tests/tst_m3ufile.cpp`
- `tests/tst_masonrylayout.cpp`
- `tests/tst_knownposts.cpp`
- `tests/tst_mediadb.cpp`
- `tests/tst_mediaentry.cpp`
- `tests/tst_mediaindex.cpp`
- `tests/tst_mediakind.cpp`
- `tests/tst_medialists.cpp`
- `tests/tst_memorycare.cpp`
- `tests/tst_memorydump.cpp`
- `tests/tst_naturalorder.cpp`
- `tests/tst_neighbours.cpp`
- `tests/tst_onlinelist.cpp`
- `tests/tst_owlasync.cpp`
- `tests/tst_owlfront.cpp`
- `tests/tst_owlqtlog.cpp`
- `tests/tst_owlserial.cpp`
- `tests/tst_playerrest.cpp`
- `tests/tst_playlistlibrary.cpp`
- `tests/tst_playlistmodel.cpp`
- `tests/tst_playlistsearch.cpp`
- `tests/tst_positionbook.cpp`
- `tests/tst_postimport.cpp`
- `tests/tst_postname.cpp`
- `tests/tst_posttags.cpp`
- `tests/tst_preferences.cpp`
- `tests/tst_previewrub.cpp`
- `tests/tst_processor.cpp`
- `tests/tst_savedsearches.cpp`
- `tests/tst_screenbrightness.cpp`
- `tests/tst_scriptbridge.cpp`
- `tests/tst_scrubplace.cpp`
- `tests/tst_searchquery.cpp`
- `tests/tst_searchscore.cpp`
- `tests/tst_seedlists.cpp`
- `tests/tst_settingswriter.cpp`
- `tests/tst_snapshotqueue.cpp`
- `tests/tst_sqlrow.cpp`
- `tests/tst_sounds.cpp`
- `tests/tst_softframes.cpp`
- `tests/tst_statefile.cpp`
- `tests/tst_stripreader.cpp`
- `tests/tst_tabs.cpp`
- `tests/tst_tagapi.cpp`
- `tests/tst_tagbrowser.cpp`
- `tests/tst_tagcache.cpp`
- `tests/tst_tagfile.cpp`
- `tests/tst_tagscan.cpp`
- `tests/tst_tagscope.cpp`
- `tests/tst_tagsuggestions.cpp`
- `tests/tst_tagwalk.cpp`
- `tests/tst_threadpriority.cpp`
- `tests/tst_threadsafety.cpp`
- `tests/tst_thumbpages.cpp`
- `tests/tst_thumbprobe.cpp`
- `tests/tst_thumbqueue.cpp`
- `tests/tst_tilelayout.cpp`
- `tests/tst_timetext.cpp`
- `tests/tst_treepath.cpp`
- `tests/tst_ui_animatedpicture.cpp`
- `tests/tst_ui_appinfo.cpp`
- `tests/tst_ui_appearance.cpp`
- `tests/tst_ui_aspectmenu.cpp`
- `tests/tst_ui_backscope.cpp`
- `tests/tst_ui_controlssurface.cpp`
- `tests/tst_ui_debugbridge.cpp`
- `tests/tst_ui_downloadfolders.cpp`
- `tests/tst_ui_downloads.cpp`
- `tests/tst_ui_drawer.cpp`
- `tests/tst_ui_drawtext.cpp`
- `tests/tst_ui_edgepulls.cpp`
- `tests/tst_ui_feednav.cpp`
- `tests/tst_ui_fullscreenfill.cpp`
- `tests/tst_ui_glass.cpp`
- `tests/tst_ui_homeback.cpp`
- `tests/tst_ui_homeplaylists.cpp`
- `tests/tst_ui_homerail.cpp`
- `tests/tst_ui_homesearch.cpp`
- `tests/tst_ui_homesteps.cpp`
- `tests/tst_ui_hometitles.cpp`
- `tests/tst_ui_icons.cpp`
- `tests/tst_ui_icontabs.cpp`
- `tests/tst_ui_idlehide.cpp`
- `tests/tst_ui_infowindow.cpp`
- `tests/tst_ui_itemmenu.cpp`
- `tests/tst_ui_lighttheme.cpp`
- `tests/tst_ui_linkchoice.cpp`
- `tests/tst_ui_logwindow.cpp`
- `tests/tst_ui_onscreenimage.cpp`
- `tests/tst_ui_playercontrols.cpp`
- `tests/tst_ui_playlistsdialog.cpp`
- `tests/tst_ui_playlistsearch.cpp`
- `tests/tst_ui_playlisttabs.cpp`
- `tests/tst_ui_preload.cpp`
- `tests/tst_ui_ratemenu.cpp`
- `tests/tst_ui_restartbutton.cpp`
- `tests/tst_ui_returnbutton.cpp`
- `tests/tst_ui_scenethumbnail.cpp`
- `tests/tst_ui_scriptbridge.cpp`
- `tests/tst_ui_scrolltop.cpp`
- `tests/tst_ui_searchbox.cpp`
- `tests/tst_ui_seekbar.cpp`
- `tests/tst_ui_selection.cpp`
- `tests/tst_ui_sounds.cpp`
- `tests/tst_ui_stagestrip.cpp`
- `tests/tst_ui_statspanel.cpp`
- `tests/tst_ui_statusnotice.cpp`
- `tests/tst_ui_tabwindow.cpp`
- `tests/tst_ui_tagscansettings.cpp`
- `tests/tst_ui_soundboost.cpp`
- `tests/tst_ui_thumbblur.cpp`
- `tests/tst_ui_thumbsettings.cpp`
- `tests/tst_ui_tileview.cpp`
- `tests/tst_ui_toast.cpp`
- `tests/tst_ui_topcorner.cpp`
- `tests/tst_ui_translation.cpp`
- `tests/tst_ui_twofingers.cpp`
- `tests/tst_ui_videogestures.cpp`
- `tests/tst_ui_viewmenu.cpp`
- `tests/tst_videoaspect.cpp`
- `tests/tst_videocover.cpp`
- `tests/tst_viewmodes.cpp`
- `tests/tst_viewtops.cpp`
- `tests/tst_android_entries.py`
- `tests/tst_arttrace.py`
- `tests/tst_jni_check.py`
- `tests/tst_liftedframes.cpp`
- `tests/tst_stillness.cpp`
- `tests/tst_stillpicture.cpp`
- `tests/tst_ui_openprompt.cpp`
- `tests/tst_unity_blocks.py`
- `tests/tst_usage.cpp`
- `tests/tst_ytdlp_zipapp.py`
- `tests/tst_ytdlpattempts.cpp`
- `tests/tst_ytdlpbundle.cpp`
- `tests/vcpkg-configuration.json`
- `tests/vcpkg.json`

## tests/data/media/
Small media files the fileinfo tests read (make.sh makes them; fate.cmake fetches FFmpeg's FATE samples, checked by SHA-256).

- `tests/data/media/bare.mp4`
- `tests/data/media/cover.mp3`
- `tests/data/media/fate.cmake`
- `tests/data/media/h264_sdr.mp4`
- `tests/data/media/lone.mp4`
- `tests/data/media/long.mp4`
- `tests/data/media/pair_audio.mp4`
- `tests/data/media/pair_video.mp4`
- `tests/data/media/make.sh`
- `tests/data/media/still.mp4`
- `tests/data/media/tracks.mkv`

## tests/quick/

- `tests/quick/CMakeLists.txt`
- `tests/quick/stub_posttags.cpp`

## tests/stubs/

- `tests/stubs/fileactions_stub.cpp`
- `tests/stubs/fileactions_stub.h`
- `tests/stubs/filebrowser_stub.cpp`
- `tests/stubs/playersession_stub.h`
- `tests/stubs/scenepreview_stub.h`
- `tests/stubs/seekpreview_stub.h`
- `tests/stubs/thumbservice_stub.cpp`
- `tests/stubs/thumbservice_stub.h`

## tests/ui/

- `tests/ui/uiharness.cpp`
- `tests/ui/uiharness.h`

## tools/termux/
Setting up a new Termux from nothing (2026-12-12): `bootstrap.sh` (the first command, by `curl … | bash`) clones the OwlView and runs `setup-termux.py`, whose steps put back the packages, the Fedora container (through `setup-fedora.py`), `native` (the maestro's `native/`), the LLVM, vcpkg, the Android SDK and NDK (patched by `termux-patch-ndk.sh`), Qt for Android, `androiddeployqt` (built from qtbase by `androiddeployqt/CMakeLists.txt`), and build the maestro and the app.

- `tools/debug-bridge.sh`
- `tools/lldb.sh`
- `tools/phone-shell.sh`
- `tools/termux/androiddeployqt/CMakeLists.txt`
- `tools/termux/bootstrap.sh`
- `tools/termux/setup-termux.py`
- `tools/termux/termux-patch-ndk.sh`

## triplets/
vcpkg triplets (arm64-android36).

- `triplets/arm64-android36.cmake`
- `triplets/arm64-termux-app.cmake`
- `triplets/arm64-termux.cmake`
- `triplets/termux-toolchain.cmake`

## vendor/
The hello3d MCP's third-party sources (README.md: from where, which commits, what changed).

- `vendor/README.md`
- `vendor/hello3dmcp-frontend/.gitignore`
- `vendor/hello3dmcp-frontend/README.md`
- `vendor/hello3dmcp-frontend/docs/3d-app-notes/camera-centric-coordinates.md`
- `vendor/hello3dmcp-frontend/docs/3d-app-notes/color-models-reference.md`
- `vendor/hello3dmcp-frontend/docs/setup-guides/netlify-setup.md`
- `vendor/hello3dmcp-frontend/hello3dmcp-frontend-hello3dllm.code-workspace`
- `vendor/hello3dmcp-frontend/index.html`
- `vendor/hello3dmcp-frontend/package-lock.json`
- `vendor/hello3dmcp-frontend/package.json`
- `vendor/hello3dmcp-frontend/public/models/gltf/LeePerrySmith/LeePerrySmith.glb`
- `vendor/hello3dmcp-frontend/public/vite.svg`
- `vendor/hello3dmcp-frontend/src/Application.js`
- `vendor/hello3dmcp-frontend/src/AreaLight.js`
- `vendor/hello3dmcp-frontend/src/CameraController.js`
- `vendor/hello3dmcp-frontend/src/InteractionModeManager.js`
- `vendor/hello3dmcp-frontend/src/Model.js`
- `vendor/hello3dmcp-frontend/src/RayPicker.js`
- `vendor/hello3dmcp-frontend/src/RotationController.js`
- `vendor/hello3dmcp-frontend/src/SceneManager.js`
- `vendor/hello3dmcp-frontend/src/WebSocketClient.js`
- `vendor/hello3dmcp-frontend/src/constants.js`
- `vendor/hello3dmcp-frontend/src/main.js`
- `vendor/hello3dmcp-frontend/src/style.scss`
- `vendor/hello3dmcp-frontend/src/utils/color/color.js`
- `vendor/hello3dmcp-frontend/src/utils/coordinates/CoordinateSystem.js`
- `vendor/hello3dmcp-frontend/vite.config.js`
- `vendor/hello3dmcp-server/.env`
- `vendor/hello3dmcp-server/.env.example`
- `vendor/hello3dmcp-server/.gitignore`
- `vendor/hello3dmcp-server/README.md`
- `vendor/hello3dmcp-server/build-mcpb.js`
- `vendor/hello3dmcp-server/docs/RAG-explanation.md`
- `vendor/hello3dmcp-server/docs/from-single-user-to-multi-user.md`
- `vendor/hello3dmcp-server/docs/high-level-command-language-notes.md`
- `vendor/hello3dmcp-server/docs/llm_api_audit.md`
- `vendor/hello3dmcp-server/docs/manifest-json-usage.md`
- `vendor/hello3dmcp-server/docs/mcp-inspector-screenshot.png`
- `vendor/hello3dmcp-server/docs/mcp-notes/bidirectional-communication-flow.md`
- `vendor/hello3dmcp-server/docs/mcp-notes/bidirectional-communication-testing.md`
- `vendor/hello3dmcp-server/docs/mcp-notes/claude-state-memory.md`
- `vendor/hello3dmcp-server/docs/mcp-notes/context-vs-query-decision.md`
- `vendor/hello3dmcp-server/docs/mcp-notes/mcp-server-deployment.md`
- `vendor/hello3dmcp-server/docs/mcp-notes/mcp-server-vs-web-server.md`
- `vendor/hello3dmcp-server/docs/mcp-notes/tool-routing-explanation.md`
- `vendor/hello3dmcp-server/docs/mcp-notes/toward-bidirectional-communication.md`
- `vendor/hello3dmcp-server/docs/mcp-package-implementation-plan.md`
- `vendor/hello3dmcp-server/docs/regarding-llm-aware-apps.md`
- `vendor/hello3dmcp-server/docs/setup-guides/chatgpt-setup.md`
- `vendor/hello3dmcp-server/docs/setup-guides/claude-desktop-setup.md`
- `vendor/hello3dmcp-server/docs/setup-guides/hosting-issues.md`
- `vendor/hello3dmcp-server/docs/setup-guides/netlify-setup.md`
- `vendor/hello3dmcp-server/docs/state-manipulation.md`
- `vendor/hello3dmcp-server/docs/version-sync-cheat-sheet.md`
- `vendor/hello3dmcp-server/docs/zod-schemas.md`
- `vendor/hello3dmcp-server/esbuild.config.js`
- `vendor/hello3dmcp-server/hello3d-mcp-server-with-hello3dllm.code-workspace`
- `vendor/hello3dmcp-server/hello3d-mcp-server-with-igvweb-mcp.code-workspace`
- `vendor/hello3dmcp-server/manifest.json`
- `vendor/hello3dmcp-server/package-lock.json`
- `vendor/hello3dmcp-server/package.json`
- `vendor/hello3dmcp-server/scripts/sync-version.js`
- `vendor/hello3dmcp-server/server.js`
- `vendor/hello3dmcp-server/src/utils/color/color.js`

## web/
The interface alone, in a browser: the app's QML on Qt for WebAssembly, with invented data.

- `web/CMakeLists.txt`
- `web/README.md`
- `web/build.py`
- `web/src/bases.cpp`
- `web/src/bases.h`
- `web/src/bytes.h`
- `web/src/double.cpp`
- `web/src/double.h`
- `web/src/imports.qml`
- `web/src/main.cpp`
- `web/src/mediaplayer.cpp`
- `web/src/mediaplayer.h`
- `web/src/onethread/logthread.cpp`
- `web/src/onethread/worker.cpp`
- `web/src/pch.h`
- `web/src/pictures.cpp`
- `web/src/pictures.h`
- `web/src/texts.cpp`
- `web/src/texts.h`
- `web/src/webgpu/cube.wgsl`
- `web/src/webgpu/cubepicture.cpp`
- `web/src/webgpu/cubepicture.h`
- `web/src/webgpu/cubeview.cpp`
- `web/tools/get_qt.py`
- `web/tools/make_doubles.py`
- `web/ts/app/files.mts`
- `web/ts/app/home.mts`
- `web/ts/app/kinds.mts`
- `web/ts/app/lists.mts`
- `web/ts/app/player.mts`
- `web/ts/bundle.mts`
- `web/ts/check.mts`
- `web/ts/doubles.mts`
- `web/ts/package-lock.json`
- `web/ts/package.json`
- `web/ts/page.mts`
- `web/ts/rcc.mts`
- `web/ts/rcc.test.mts`
- `web/ts/serve.mts`
- `web/ts/site.mts`
- `web/ts/tab.mts`
- `web/ts/tab.test.mts`
- `web/ts/tsconfig.json`
- `web/ts/tsconfig.page.json`

## Repository root

- `.clang-format`
- `.clang-tidy`
- `.clangd`
- `.gitignore`
- `.mcp.json`
- `.qmllint.ini`
- `AutorDone.md`
- `AutorTodo.md`
- `CLAUDE.md`
- `CMakeLists.txt`
- `CMakePresets.json`
- `Doxyfile`
- `README.md`
- `README.pt-BR.md`
- `TODO.md`
- `VERSION`
- `build.gradle.kts`
- `done.md`
- `gradle.properties`
- `gradlew`
- `gradlew.bat`
- `pyrightconfig.json`
- `qml-preview.sh`
- `run-termux.sh`
- `settings.gradle.kts`
- `setup-fedora.py`
- `setup.py`
- `skills-lock.json`
- `transcricao-2026-10-25.md`
- `vcpkg-configuration.json`
- `vcpkg.json`
- `x11.sh`
