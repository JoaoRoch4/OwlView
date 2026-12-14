# Testes

**Português** · [English](Testes-en.md)

`tests/` é um projeto CMake próprio: um executável Qt Test por `tst_<nome>.cpp`, compilado com os fontes do app de que ele precisa e um stub do `ThumbService` (`tests/stubs/`).

## Onde rodam

**Na nuvem**, não no celular (é lento e esquenta). O workflow `Tests` (`.github/workflows/tests.yml`) roda nos pushes que mexem em `src/`, `tests/`, no QML (`MediaPlayer/`, `MediaControls/`, `Config/`), no port `ports/owl/` ou no próprio workflow, e compila com o clang 23; à mão:

```sh
gh workflow run tests.yml --ref main
```

Ele também grava em vídeo, num Xvfb, os gestos dos testes do trilho da tela inicial e do cabeçalho das gavetas, e guarda as capturas como artifact.

No celular, nativo, a partir de `tests/`:

```sh
cmake --preset termux && cmake --build --preset termux && ctest --preset termux
ctest --preset termux -R <nome>     # um teste só
```

O build dos testes fica em `build/build-tests/`. O `tests/CMakePresets.json` só tem os presets `termux` e `ci`: no PC, use a nuvem.

## Testes pela tela

Toda adição é testada também **pela tela**: o teste carrega o QML de verdade, com os objetos C++ de verdade, e toca, segura e arrasta como o usuário, depois confere o efeito no model e no que o QML mostra.

- A base é `tests/ui/uiharness.{h,cpp}`: a janela, `load()`, `find()` por `objectName`, `tap()`, `hold()`, `drag()`, `shot()`.
- Um teste novo é `tst_ui_<nome>.cpp` com `add_ui_test(<nome>)` no `tests/CMakeLists.txt`.
- Arrastar é `mousePress`, vários `mouseMove` além do limiar e `mouseRelease`: um salto só não vira arrasto.
- Esperar a UI é `QTRY_COMPARE`/`QTRY_VERIFY` ou `QSignalSpy`, nunca um `qWait` fixo.
- Exemplos: `tst_ui_downloads.cpp`, `tst_ui_homerail.cpp`, `tst_ui_scriptbridge.cpp`.

## Outros testes

- **Protocolo em TypeScript:** `npm test` em `src/ts` (`node:test`). O job `protocol` do `Tests` confere os tipos, os testes, que o `dist/` é o que o `tsc` gera e que o contrato é igual ao do userscript.
- **Verificações do build** (`native maestro B -C`): pyright estrito, `qmllint` (categoria compiler limpa), `clangd --check`, `clang-tidy` e o analisador estático do Clang.
