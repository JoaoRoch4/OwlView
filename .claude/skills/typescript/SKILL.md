---
name: typescript
description: "Use when touching OwlView's TypeScript in src/ts: bridge.mts (Image Board Helper's server protocol), debug.mts (the /debug routes), contract.d.ts, app.d.ts, the *.test.mts tests, dist/bridge.mjs or dist/debug.mjs, tsconfig.json, tsconfig.build.json or package.json; when the contract with the userscript changes; when the Tests workflow's protocol job fails (types, \"dist differs\", node:test, the contract diff); when bumping TypeScript or @types/node; when the bridge log shows a QJSEngine error (SyntaxError, ReferenceError on TextDecoder, Buffer or URL). Not for i18n/*.ts, which are Qt Linguist XML."
---

# OwlView's TypeScript: the protocol that runs in a QJSEngine

`src/ts` is the one part of the app's logic written in TypeScript (the user's exception
to "logic is C++", 2026-11-18). **It runs in Qt's V4 engine (`QJSEngine`), not in Node
and not in a browser:** `BridgeServer` imports `:/ts/bridge.mjs` (`OWL_BRIDGE_PROTOCOL`)
from the APK's resources, which is tsc's output committed in `dist/`. Node only runs the
tests. So the code is type-checked twice, once as the tests see it and once as V4 does,
and anything V4 lacks has to fail the check, not the phone.

## Where things are

| What | Where |
|---|---|
| The protocol (routes, HTTP framing, the bearer token) | `src/ts/bridge.mts` |
| The debug app's `/debug/*` routes | `src/ts/debug.mts` (in every APK: an import can't be left out; the release answers 404) |
| The contract with the userscript | `src/ts/contract.d.ts`, byte for byte ImageBoardHelper's `types/qtmediaplayer.d.ts` |
| What C++ hands the protocol as `app` | `src/ts/app.d.ts` = `ScriptBridge`'s `Q_INVOKABLE`s; the tests stand in a fake |
| The output the app loads | `src/ts/dist/bridge.mjs` and `dist/debug.mjs`, **committed** (the build needs no Node) |
| How it gets into the APK | `qt_add_resources(... "bridge_protocol" PREFIX "/ts")` in `CMakeLists.txt`; `tests/CMakeLists.txt` embeds it the same way |
| The C++ transport | `src/connection/bridge/bridgeserver.{h,cpp}` (`importModule`) |
| The cloud's check | `.github/workflows/tests.yml`, job `protocol` |

## Two configs, two targets

- `tsconfig.json` (`npm run check`, nothing emitted): ES2022 with Node's types, the
  tests included.
- `tsconfig.build.json` (`npm run build`, emits `dist/`): **ES2016 with no types at
  all** (`"types": []`), the edition Qt documents for V4. `TextDecoder`, `TextEncoder`,
  `Buffer` and `URL` don't exist there, so they don't type-check there. Bytes cross the
  boundary as Latin-1 strings, one character per byte, and replies are ASCII (JSON
  escapes the rest).
- Both are strict, plus `noUncheckedIndexedAccess`, `exactOptionalPropertyTypes`,
  `erasableSyntaxOnly` (no `enum`, `namespace` or parameter properties) and
  `verbatimModuleSyntax` (`import type` for types).
- Imports name the `.mts` file (`'./debug.mts'`, which Node runs in the tests);
  `rewriteRelativeImportExtensions` turns them into `./debug.mjs` in `dist/`.
- `bridge.mts`'s header is the syntax rule: only what tsc erases, nothing past ES2016
  (no optional chaining, no spread, no classes). Read it before writing.

## Commands

From `src/ts`, in the container:

```sh
npm ci                 # node_modules holds TypeScript 7's binary for this platform only
npm run check          # both configs
npm run build          # dist/: commit it with the .mts change
npm test               # node --test bridge.test.mts debug.test.mts
git diff --exit-code -- dist   # what the cloud does: dist must be tsc's output
```

- **A change to `dist/` is a change to the app:** bump the patch in `VERSION` in the
  same commit (root `CLAUDE.md`, "Versão"). A `package.json` or lockfile change whose
  `dist/` comes out identical doesn't change the app.
- New C++ behaviour behind `app`: the `Q_INVOKABLE` in `ScriptBridge`, its signature in
  `app.d.ts`, the fake in the tests, and a test.

## The contract

`contract.d.ts` and ImageBoardHelper's `types/qtmediaplayer.d.ts` are one file in two
repositories. The cloud diffs this one against **ImageBoardHelper's `main`**, so a
contract change lands there first (or in the same hour), then here, else the `protocol`
job is red. Keep old scripts working: a new field is optional (`md5?`), never a renamed
or retyped one. The intent extras (`…extra.MODE`, `POST_*`) are the same contract.

## TypeScript 7

Every project here is on TypeScript 7 (the user, 2026-12-22: "atualiza todos pro 7"),
the native compiler: it has no `tsserver.js`, so typescript-language-server can't serve
it. The LSP is TypeScript 7's own, `tsc --lsp --stdio` (the `typescript-native-lsp@local`
plugin, through `~/.local/bin/ts-native-lsp`). The plugin also claims `i18n/*.ts`,
which are Qt Linguist XML: ignore what it says there.

## Common mistakes

| Symptom | Cause |
|---|---|
| Tests pass, the app's bridge throws `ReferenceError` | an API V4 lacks; `npm run check` would have failed the build config, if it ran |
| `protocol` job: `dist` differs | `.mts` changed without `npm run build`, or built with another TypeScript |
| `protocol` job: contract diff | the userscript's side isn't on ImageBoardHelper's `main` yet |
| `npm ci` fine, `tsc` "not found for this platform" | `node_modules` made on the other side (Termux vs container) |
| `SyntaxError` loading `:/ts/bridge.mjs` | syntax past ES2016 in `dist/` (check the build config's target) |
