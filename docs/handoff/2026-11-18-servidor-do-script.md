# Passagem: o servidor do Image Board Helper, com o protocolo em TS (2026-11-18)

Para a próxima sessão do Claude. A conversa inteira está em `docs/transcricao-2026-11-17-18.md`; o desenho aprovado, em `docs/superpowers/specs/2026-11-18-servidor-do-script-em-ts-design.md` (leia primeiro).

## Onde está

- **Branch `script-bridge`** do QtMediaPlayer, na worktree `~/projects/QtMediaPlayer/.claude/worktrees/script-bridge`. No GitHub desde 2026-11-18 (`origin/script-bridge`, sem PR; os workflows do app só disparam sozinhos no `main`).
- Rebaseada no `main` do app (`0de33be`) em 2026-11-18. Conflitos resolvidos: `downloadmanager.cpp` (o `--referer` entrou no laço de tentativas do yt-dlp, e o `named` convive com o `emit linkNamed`), `Main.qml` e `SettingsPanel.qml` (Permissões e Image Board Helper lado a lado).
- Commits nela, por cima do `main`: os 6 do servidor de 2026-11-14 (`bridgeprotocol`, `Preferences`, `DownloadManager`/`ReduceManager`, `ScriptBridge` + `BridgeService` + a seção nas Configurações, CLAUDE.md), o design (`8892a0e`) e um WIP (`c24cd3b`) com `src/ts/contract.d.ts` (cópia idêntica do `types/qtmediaplayer.d.ts` do script) e `src/ts/app.d.ts` (a fachada que o C++ entrega ao TS).
- **Nada foi compilado ainda**, nem o C++ antigo da branch.
- O app instalado no celular é de 2026-11-16, sem servidor: o painel do script diz "App sem resposta".

## O que o usuário decidiu (não reabrir)

- **O protocolo vai para `src/ts/`** ("cria um módulo ts em src/ts para lidar com a comunicação com o script"; escolheu "Lado do app em TS" e aprovou o desenho). O C++ fica só com o transporte. O `bridgeprotocol.{h,cpp}` sai. O CLAUDE.md da raiz ganha a exceção à regra "QML só para UI, lógica em C++": o protocolo roda num `QJSEngine` fora do QML.
- **`BridgeService` com notificação fixa que mostra o estado da conexão** ("cria notificação fixa que mostra o status da conexão, que também ajuda o app a ficar ligado"). O texto e a hora estão no design.
- **Nada de Shizuku para manter o app vivo.** Medido em 2026-11-18: o `cached_apps_freezer` do celular está desligado, e o app foi **morto pelo lmkd** (`LOW_MEMORY`, importância 400). As isenções já existem (deviceidle whitelist, `RUN_ANY_IN_BACKGROUND`, standby 5). O que protege é o serviço em primeiro plano (importância 125).
- **BoringSSL do vcpkg só se precisar**; pelo desenho não precisa (token de `QRandomGenerator::system()`, sem TLS).
- **APK pelo `./buildApk.py -g`** (a nuvem compila, o celular assina e instala). Os testes também rodam na nuvem (regra do app).
- **A parte do celular é com o Claude, pelo adb** ("usa o adb ou shizuku pra isso"): ligar a opção do servidor, conferir a notificação, copiar o token para o painel do script. O usuário não precisa tocar no celular.

## Próximos passos, em ordem

1. **`src/ts/bridge.mts`**, com os testes primeiro (`bridge.test.mts`, `node:test`): portar o `src/bridgeprotocol.cpp` ponto a ponto. Os 31 casos do `tests/tst_scriptbridge.cpp` viram testes TS: leitor incremental, `sameSecret`, rotas, erros (400, 401, 404, 405, 413, 500), nomes dos estados, `toHttp`, nenhum CORS.
   - Exporta `newParser()` e `respond(parser, token, app)`, que devolve `{http, status, event}`. O `event` (`status`, `queued`, `progress`, `unauthorized`, `badRequest`, `notFound`, `error`) alimenta o texto da notificação.
   - Os bytes atravessam como strings Latin-1. UTF-8 escrito à mão em TS: o V4 do Qt não tem `TextEncoder`/`TextDecoder` nem `URL`. A validação de link (http/https com host) é por expressão regular.
2. **`src/ts/package.json`** (`typescript@7.0.2`, `@types/node`) e dois tsconfig:
   - `tsconfig.json`: só checagem, `noEmit`, inclui os testes, `allowImportingTsExtensions`.
   - `tsconfig.build.json`: emite só `bridge.mts`, `target`/`lib` ES2019 (o V4 é a dúvida; o teste C++ prova), `erasableSyntaxOnly`.
   - O `dist/bridge.mjs` gerado fica **commitado**. `node_modules` no `.gitignore`.
3. **C++:**
   - O `ScriptBridge` carrega `:/ts/bridge.mjs` com `QJSEngine::importModule` (conferido na doc do Qt 6.11; um engine na thread da GUI). Expõe `version()`, `queueDownload(url, referer, title, reduce)` e `downloadState(id)` (devolve um `QJSValue` objeto ou `null`) como `Q_INVOKABLE` numa fachada (`BridgeApp`).
   - Tira o `bridgeprotocol` do `CMakeLists.txt` e põe o `.mjs` como recurso Qt (`/ts`).
   - `BridgeService.java` ganha `update(context, title, text, whenMs)` (um `notify()` com o mesmo id); o C++ chama no máximo uma vez por segundo, com textos em `tr()`.
4. **Testes C++:**
   - `tests/tst_scriptbridge.cpp`, reduzido ao transporte: o servidor de verdade, pedidos por `QTcpSocket`, a fachada sobre um `DownloadManager` de teste. Prova que o V4 roda o `.mjs`.
   - `tests/tst_ui_scriptbridge.cpp`: a seção como `MediaPlayer/ScriptBridgeSettings.qml`, com `objectName`s (`bridgeToggle`, `bridgeToken`, `bridgeCopy`, `bridgeNewToken`), pelo `tests/ui/uiharness` (veja o `tst_ui_downloads.cpp`). Ligar a chave faz o servidor escutar; Copiar põe o token na área de transferência; Novo token troca o token.
   - Registre-o com `add_ui_test(scriptbridge)` e ponha `scriptbridge` e o `bridge.mjs` no `AppTypes` do `tests/CMakeLists.txt`.
5. **CI do app** (`.github/workflows/tests.yml`): um job para o TS, com `npm ci` em `src/ts`, `tsc` e `git diff --exit-code dist`, `node --test`, e o contrato comparado com o do script pela API do GitHub (`curl -H "Accept: application/vnd.github.raw" https://api.github.com/repos/JoaoRoch4/ImageBoardHelper/contents/types/qtmediaplayer.d.ts`, que é público).
6. **Push da branch e nuvem verde:** o Tests e o Build APK (`gh run list`, `gh run view <id> --log-failed`). Antes do push, `clang-format` em todo C++ editado (estilo Google; o hook já formata o que o Claude edita) e `qmllint` limpo no QML novo.
7. **No celular, tudo pelo adb:**
   - `./buildApk.py -g` assina e instala (`adb install -r -g`; **nunca desinstale**).
   - Abra o app, ligue Configurações → Image Board Helper → Servidor (`adb shell input tap`, com coordenadas de um `screencap`), e confira a notificação (`dumpsys notification | grep -A5 qtmediaplayer`).
   - O token: leia-o do `screencap` ou pelo botão Copiar mais a área de transferência.
   - `curl` do container em `127.0.0.1:8745`: `/v1/status` com e sem token, um `POST /v1/download` e o `GET` do progresso.
   - Cole o token no painel do script: o campo "Token do app", no shadow DOM, pelo `mcp__phone__eval` disparando um `input`. Depois o ⬇ App e o ⚡ 1080p num post de vídeo do rule34.
8. **Merge no `main` do app** (com tudo verde) e push.
   - Atualize o CLAUDE.md do app: a seção Image Board Helper deixa de dizer "Planejado", e entra a exceção da regra.
   - Atualize também o `tests/CLAUDE.md` do app, que ainda diz que a base de testes de tela não existe.
   - No Image Board Helper: a tarefa aberta 4 do CLAUDE.md e a linha do `appBridge`.

## Cuidados

- O commit precisa da identidade por `-c` (o `~/.gitconfig` não tem): `~/.cache/ibh-port/gc.sh commit …` faz isso.
- Builds nativos pesados: `-j 2`/`-j 3`, confira o `MemAvailable` antes e rode um por vez. Aqui, prefira a nuvem.
- O `main` do Image Board Helper está em `e855518` (2.1.1), com tudo publicado.
