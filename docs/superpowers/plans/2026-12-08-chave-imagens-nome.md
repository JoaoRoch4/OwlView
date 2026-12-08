# A chave do rule34 pelo script, imagens e GIFs pelo ⬇ App, o arquivo pelo id: plano de implementação

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** A chave do rule34 vai do script ao gallery-dl do app, o ⬇ App manda também imagens e GIFs pelo servidor do app, e todo download de um post se chama `<id>.<ext>`.

**Architecture:** O contrato ganha `AppPost.apiKey`; o protocolo (`bridge.mts`) a entrega por `app.setApiKey`, o `ScriptBridge` ao `BoardLogins` (criado pelo `main()`), e o `DownloadManager` passa o login do site ao `gallerydl::run()`. O nome vem de duas funções puras novas em `postimport` (`postFileName`, `freePath`), usadas pelos três caminhos de download (yt-dlp, libcurl, gallery-dl). No script, o ⬇ App aparece em imagens e GIFs e manda o arquivo original só pelo servidor.

**Tech Stack:** C++23, Qt 6.12.1 (Qt Test), TypeScript (Node 24, `node --test`), o userscript (TypeScript sem empacotador, Playwright no `smoke`).

**Spec:** `docs/superpowers/specs/2026-12-08-chave-imagens-nome-design.md` (leia antes de cada tarefa).

## Global Constraints

- Dois repositórios. **OwlView** numa worktree da `main`, branch `feat/ibh-key-images`; **ImageBoardHelper** (`~/projects/ImageBoardHelper`) numa worktree da `main` dele, branch `feat/app-images`. O `CLAUDE.md` de cada um vale em toda tarefa dele.
- **O primeiro commit da `feat/ibh-key-images`** é este plano e o desenho (`docs/superpowers/specs/2026-12-08-chave-imagens-nome-design.md`), que nasceram sem commit no checkout da `main`: copie os dois para a worktree, faça o commit e apague as cópias do checkout da `main`.
- **Não rode junto com a pesquisa por tags** (`docs/superpowers/plans/2026-12-08-pesquisa-por-tags.md`): as Tarefas 3 e 12 dela mexem em `postimport.cpp`, `downloadmanager.cpp`, `scriptbridge.cpp`, `tst_downloadmanager.cpp` e `tst_postimport.cpp`, e as duas sobem o `VERSION`. Este plano vai primeiro; a pesquisa retoma da Tarefa 2 numa branch tirada da `feat/ibh-key-images` pronta (ou da `main`, se o usuário já a tiver mesclado).
- OwlView: o `CLAUDE.md` da raiz, `src/CLAUDE.md` e `tests/CLAUDE.md`: C++ no estilo Google (`clang-format --dry-run --Werror` limpo), Javadoc, namespace da pasta, nenhum `reinterpret_cast`, nada gravado em disco na thread da GUI, endereços só em `src/core/addresses.h`.
- **Testes só na nuvem** (OwlView): empurre a branch e rode `gh workflow run tests.yml --ref feat/ibh-key-images`; leia o passo Run (`grep -E "tests passed|tests failed|<teste>"`). Os do `src/ts` (`npm test` em `src/ts`) rodam no container (são Node puro, leves). Nunca compile o app nem os testes Qt no celular.
- Todo commit que muda o app sobe o patch do `VERSION` (hoje `0.0.59` na `main`; a pesquisa por tags sobe a mesma linha em outra branch: num conflito, fica a maior mais um).
- O contrato é lei: `types/qtmediaplayer.d.ts` do script e `src/ts/contract.d.ts` do app são **idênticos byte a byte** (`cmp`). Mudou um, muda o outro no mesmo dia.
- `src/ts/dist/bridge.mjs` é commitado: `npm run build` em `src/ts` antes de cada commit que muda o `bridge.mts`.
- **A chave nunca** num log, numa URL, no `downloads.json`, numa linha de comando nem num cabeçalho CORS. As linhas de log dizem o site e "key saved" ou "key refused", só isso.
- Script: o gerado `image-board-helper.user.js` nunca é editado à mão (`npm run build`; `npm run check` confere); toda string nova nas duas tabelas do `I18N` (`src/core/strings.ts`, inglês e português); versão `2.4.0` no `@version` de `src/header.txt` e uma entrada no `CHANGELOG.md`.
- Textos novos do app em inglês (`tr`); nenhum texto novo de tela no app neste plano.

## Review Focus

1. **Uma chave errada ou estranha no `post`** (texto que não é a linha `&api_key=…&user_id=…`, número, `null`): o download segue normalmente, e a chave antiga do app fica. Testes na Tarefa 1 (`a bad key doesn't stop the download`) e na Tarefa 2 (`BoardLogins` recusa e guarda a anterior, já coberto por `badInputKeepsTheOld`).
2. **A chave aparecendo onde não deve:** no log do protocolo, nos argumentos do gallery-dl ou em `downloads.json`. Testes na Tarefa 1 (`the key never reaches the log`) e na Tarefa 3 (`theKeyGoesInTheConfigFileOnly`).
3. **O mesmo id de outro site já na pasta:** o arquivo dele fica intacto e o novo vai como `<id> (2).<ext>`. Teste na Tarefa 4 (`anotherSitesSameIdGetsTwo`).
4. **Pausar e retomar um post pela libcurl:** o `.part` tem o nome pelo id e a retomada continua dele. Teste na Tarefa 4 (`aPostImagePausesAndResumesUnderItsId`).
5. **Uma imagem ainda na amostra quando o usuário toca ⬇ App:** vai o original, nunca a URL de `/samples/`. Teste na Tarefa 6 (`smoke`: `app download sends the original`).

---

### Task 1: O contrato e o protocolo levam a chave

**Files:**
- Modify: `src/ts/contract.d.ts` (`AppPost`, comentário de `AppDownloadRequest.url`)
- Modify: `src/ts/app.d.ts` (`BridgeApp.setApiKey`)
- Modify: `src/ts/bridge.mts` (`readPost`, `queue`)
- Modify: `src/ts/dist/bridge.mjs` (gerado)
- Test: `src/ts/bridge.test.mts`

**Interfaces:**
- Produces (contrato, texto exato a copiar no script na Tarefa 5): em `AppPost`, depois de `source`:
  ```ts
  /**
   * The user's API key for this site, as the script keeps it
   * ("&api_key=…&user_id=…"), sent only for the site whose key it is
   * (rule34.xxx) and only to the app's server (an intent never carries it).
   * The app keeps it for site and gives it to gallery-dl; it is never logged.
   */
  apiKey?: string
  ```
  e o comentário de `AppDownloadRequest.url` passa a: `/** The file's http(s) link, the site's fast host included: a video, an image or a GIF, always the original (never a sample). */`
- Produces (`app.d.ts`): `setApiKey(site: string, key: string): boolean` em `BridgeApp`, com o Javadoc "Keeps key for the board at site (its host); false, and the old key kept, when it isn't one."
- Produces (`bridge.mts`): `readPost` devolve também `site` e `apiKey` (`QueuedPost { url; json; site: string; apiKey: string }`, `''` para nenhum); o `queue` chama `app.setApiKey(post.site, post.apiKey)` **antes** do `queueDownload`, só quando `apiKey !== ''`, e ignora o resultado (o download segue).

- [ ] **Step 1: Os testes que falham** (em `describe` do download, no estilo de `a post with its tags`; o `FakeApp` ganha `keys: Array<{ site: string; key: string }>` e `setApiKey` que empurra nele e devolve `this.keyOk`, `true` por padrão):
  - `a post's key reaches the app`: `post` com `site: 'rule34.xxx'` e `apiKey: '&api_key=abc&user_id=9'` → 202; `app.keys` é `[{ site: 'rule34.xxx', key: '&api_key=abc&user_id=9' }]`; o JSON do post (`app.posts[0].json`) não tem `apiKey` nem o texto `abc`.
  - `a bad key doesn't stop the download`: com `keyOk = false` → 202 e o `queueDownload` aconteceu; com `apiKey: 42` → 400 `"post.apiKey isn't text"` (um tipo errado é erro de protocolo; um texto que não é chave é o app que recusa).
  - `no key, no call`: `post` sem `apiKey`, com `apiKey: ''` e com `apiKey: null` → `app.keys` vazio.
  - `the key never reaches the log`: o `respond(...)` de um POST com a chave tem `log` sem `abc`.
- [ ] **Step 2: Rodar e ver falhar:** `cd src/ts && npm test` → os quatro falham (o `FakeApp` não compila sem `setApiKey` no `app.d.ts`, ou o `keys` fica vazio).
- [ ] **Step 3: Implementar** o contrato, o `app.d.ts` e o `bridge.mts` como em Interfaces.
- [ ] **Step 4: Rodar e ver passar:** `npm test` → todos passam; `npm run build` regenera `dist/bridge.mjs`.
- [ ] **Step 5: Commit** (sobe o `VERSION`): `git add src/ts VERSION && git commit -m "A chave do site no post do contrato (0.0.60)"`.

### Task 2: A ponte guarda a chave no `BoardLogins`, que o `main()` cria

**Files:**
- Modify: `src/connection/bridge/bridgeserver.h` (`BridgeApp::setApiKey`)
- Modify: `src/connection/bridge/scriptbridge.cpp` (`ManagerApp::setApiKey`)
- Modify: `src/main.cpp` (cria o `BoardLogins`)
- Modify: `tests/tst_scriptbridge.cpp`, `tests/tst_debugbridge.cpp`, `tests/tst_ui_scriptbridge.cpp` (os `FakeApp`)
- Test: `tests/tst_scriptbridge.cpp`

**Interfaces:**
- Consumes: `setApiKey(site, key)` do protocolo (Tarefa 1).
- Produces: `Q_INVOKABLE virtual bool setApiKey(const QString& site, const QString& key) = 0;` em `BridgeApp`. O `ManagerApp` chama `owl::connection::gallery::BoardLogins::instance()->setApiKey(site, key)` (falso sem instância) e escreve `qInfo("script bridge: %s key saved")` ou `"... key refused"` com só o site.
- Produces: no `main()`, `owl::connection::gallery::BoardLogins board_logins;` logo depois do `media_db`, antes do engine (vive o app inteiro; `BoardLogins::instance()` passa a existir no app).

- [ ] **Step 1: O teste que falha** `aPostsKeyReachesTheApp`: o `FakeApp` de `tst_scriptbridge` ganha `QList<QPair<QString, QString>> keys` e `setApiKey` que guarda e devolve `true`; um `post(...)` pelo socket com `"post":{"url":"https://rule34.xxx/index.php?page=post&s=view&id=1","site":"rule34.xxx","id":"1","apiKey":"&api_key=abc&user_id=9"}` → 202, e `keys == {{"rule34.xxx", "&api_key=abc&user_id=9"}}`. Os `FakeApp` de `tst_debugbridge` e `tst_ui_scriptbridge` ganham um `setApiKey` que devolve `false`.
- [ ] **Step 2: Empurrar e ver falhar na nuvem** (`gh workflow run tests.yml --ref feat/ibh-key-images`): não compila (`setApiKey` não existe no `BridgeApp`).
- [ ] **Step 3: Implementar** o `BridgeApp`, o `ManagerApp` e o `main()` como em Interfaces.
- [ ] **Step 4: Empurrar e ver passar:** `tst_scriptbridge` passa; `tst_debugbridge` e `tst_ui_scriptbridge` continuam verdes.
- [ ] **Step 5: Commit** (sobe o `VERSION`): "A ponte guarda a chave do site no BoardLogins (0.0.61)".

### Task 3: A chave chega ao gallery-dl

**Files:**
- Modify: `src/jobs/downloadmanager.cpp` (`fetchGallery` e o `fillTags`: as duas chamadas de `gallery::run`)
- Modify: `tests/CMakeLists.txt` (`boardlogins.{h,cpp}` nas duas listas que têm `downloadmanager.cpp`: o `add_qt_test(downloadmanager …)` e a do `AppTypes`)
- Test: `tests/tst_downloadmanager.cpp`

**Interfaces:**
- Consumes: `BoardLogins::instance()`, `BoardLogins::loginFor(const QString& site) -> BoardLogin` (já existem; o site é o host do board, `"rule34.xxx"`).
- Produces: uma função local `owl::connection::gallery::BoardLogin loginOf(const QUrl& post)` em `downloadmanager.cpp`: o host de `post` sem o `www.` inicial, `loginFor` dele, `{}` sem instância. As duas chamadas passam `loginOf(job.post.post)` como o `login` do `gallery::run`.

- [ ] **Step 1: Os testes que falham** (com `useFakeGalleryDl("ok")` e `FAKE_ARGS` num arquivo do `QTemporaryDir`, lido como JSON depois; cada teste começa sem o `boards.json` do modo de teste, como o `init()` do `tst_boardlogins`, e cria o seu `BoardLogins`):
  - `theKeyGoesInTheConfigFileOnly`: um `BoardLogins` vivo no teste com `setApiKey("rule34.xxx", "&api_key=abc&user_id=9")`; um post sem tags (`boardPost(false)`) → o `record.config.text` tem `"api-key":"abc"` e `"user-id":"9"`, `record.config.mode == 0600`, e nenhum item de `record.argv` contém `abc`.
  - `noKeyNoConfig`: sem chave guardada → `record` não tem `config`.
- [ ] **Step 2: Empurrar e ver falhar:** o primeiro falha (sem `config` no registro).
- [ ] **Step 3: Implementar** `loginOf` e as duas chamadas.
- [ ] **Step 4: Empurrar e ver passar** (os testes antigos de gallery-dl continuam verdes).
- [ ] **Step 5: Commit** (sobe o `VERSION`): "O gallery-dl recebe a chave do site (0.0.62)".

### Task 4: Todo post se chama `<id>.<ext>`

**Files:**
- Modify: `src/library/post/postimport.h`, `src/library/post/postimport.cpp` (`postFileName`, `freePath` públicos; `importPost` com `move` usa o nome pelo id)
- Modify: `src/jobs/downloadmanager.cpp` (`fetchCurl` e `fetch`: o nome de um post)
- Modify: `tests/fakeytdlp.h` (registra o `-o`)
- Test: `tests/tst_postimport.cpp`, `tests/tst_downloadmanager.cpp`

**Interfaces:**
- Produces (em `owl::library::post`, `postimport.h`):
  - `QString postFileName(const QString& id, const QString& fileName);` → `storageSafeName(id + "." + suffix)`, com o sufixo de `fileName` (o do link); só o id se não houver sufixo.
  - `QString freePath(const QString& folder, const QString& name);` → o de hoje (sai do namespace anônimo): `name` na pasta, ou `name (2).ext` e assim por diante.
- Produces (`downloadmanager.cpp`): num job com `post.id` não vazio, o nome do arquivo é `QFileInfo(freePath(folder.path, postFileName(job.post.id, linkFileName(job.page)))).fileName()`: no `fetchCurl` no lugar do `storageSafeName(linkFileName(...))`, sem o atalho "já salvo" para um post; no `fetch` (yt-dlp) como o `-o` (o `%` trocado por `%%`, como o `outputTemplate` faz) no lugar do `outputTemplate(job.page)`. Sem post, tudo como hoje.
- Produces (`importPost`, `move = true`): o nome é `postFileName(info.id, <nome do arquivo>)` quando `info.id` não é vazio, passado pelo `freePath`.
- Produces (`fakeytdlp.h`): o script registra `out <valor do -o>` no log; `QStringList FakeYtDlp::outputs() const` devolve esses valores, na ordem.

- [ ] **Step 1: Os testes que falham.**
  - `tst_postimport`: `postFileNameKeepsTheExtension` (`postFileName("1234", "798f.mp4") == "1234.mp4"`, `("9", "a.JPEG") == "9.JPEG"`, `("9", "noext") == "9"`); `freePathCountsUp` (com `1.jpg` e `1 (2).jpg` na pasta → `…/1 (3).jpg`); `aMovedPostIsNamedByItsId` (`importPost` com `move` de `a.jpg` para um post de id `"77"` → `P/77.jpg`).
  - `tst_downloadmanager`: `aPostImageIsNamedByItsId` (`HttpStub` com `/a.jpg`, `queue(..., boardPost(true))` → `P/1.jpg`, o conteúdo é o `body()`); `aPostGifIsNamedByItsIdInVideos` (`/a.gif` → `V/1.gif`); `aPostVideoIsNamedByItsId` (`x.test/v.mp4` com `boardPost(true)` → `ytdlp.outputs().first() == "1.mp4"`); `aPostThroughGalleryDlIsNamedByItsId` (`useFakeGalleryDl("ok")`, `boardPost(false)` → `P/1.jpg`); `anotherSitesSameIdGetsTwo` (`P/1.jpg` já existe com `"old"` → o download vai para `P/1 (2).jpg` e `P/1.jpg` continua `"old"`); `aPostImagePausesAndResumesUnderItsId` (como `anImagePausesAndResumes`, com post: o `.part` na pasta de trabalho é `1.jpg.part`, e o fim é `P/1.jpg`); `theSamePostTwiceAtOnceEndsInOneFile` (como `theSameImageTwiceEndsInOneFile`, as duas com `boardPost(true)` e o `HttpStub` com `chunk_ms = 20`: as duas `Done`, o mesmo `fileAt`, um arquivo só na pasta, `1.jpg`, e nenhum `1 (2).jpg`; o nome é escolhido no começo de cada busca, então as duas escolhem `1.jpg`).
  - Os testes de hoje sem post (`anImageGoesToPicturesByCurl`, `aGifGoesToVideos`, `anImageAlreadyThereIsDone`) continuam como estão: são a prova de que o nome sem post não muda.
- [ ] **Step 2: Empurrar e ver falhar** (não compila: `postFileName` não existe).
- [ ] **Step 3: Implementar** as funções, o `importPost`, o `fetchCurl`, o `fetch` e o `fakeytdlp.h`.
- [ ] **Step 4: Empurrar e ver passar** (`tst_postimport`, `tst_downloadmanager` inteiros verdes; `aPostWithTagsIsImported` e `aPostWithoutTagsGoesThroughGalleryDl` continuam verdes).
- [ ] **Step 5: Commit** (sobe o `VERSION`): "Todo post baixado se chama pelo id (0.0.63)".

### Task 5: O script manda a chave (ImageBoardHelper)

**Files:**
- Modify: `types/qtmediaplayer.d.ts` (cópia byte a byte do `src/ts/contract.d.ts` da Tarefa 1)
- Create: `src/post/appkey.ts`
- Modify: `src/post/app.ts` (`appPost`), `src/thumbs/marks.ts` (`export` do `apiKey`)
- Create: `tools/appkey.test.mts`; Modify: `package.json` (o `test:tools` inclui o arquivo novo)

**Interfaces:**
- Consumes: o contrato da Tarefa 1 (`AppPost.apiKey`).
- Produces: `export function appKeyFor(site: string, key: string): string | undefined` em `src/post/appkey.ts`, sem imports: devolve `key` só quando `site === 'rule34.xxx'` e `key !== ''`; senão `undefined`.
- **Como o teste chega ao módulo:** o `tools/appkey.test.mts` **não** importa `../src/post/appkey.ts` (o `package.json` não tem `"type": "module"`, então o `tsc -p tools` leria o `.ts` como CommonJS e o `verbatimModuleSyntax` recusaria o `export`, deixando o `npm run check` vermelho). Ele lê o texto do arquivo, apaga os tipos com o `stripTypeScriptTypes` de `node:module` (o mesmo que o `tools/build.mts` usa) e o importa como `data:text/javascript,<texto>`; o `tools/tsconfig.json` não muda.
- Produces: `appPost` põe `post.apiKey = appKeyFor(location.host, apiKey())` quando não é `undefined` (o `appPost` só vai ao servidor; o intent não o usa).

- [ ] **Step 1: Os testes que falham** (`tools/appkey.test.mts`, `node:test`): `appKeyFor('rule34.xxx', '&api_key=a&user_id=1') === '&api_key=a&user_id=1'`; `appKeyFor('safebooru.org', '&api_key=a&user_id=1') === undefined`; `appKeyFor('rule34.xxx', '') === undefined`.
- [ ] **Step 2: Rodar e ver falhar:** `npm run test:tools` → falha (o módulo não existe).
- [ ] **Step 3: Implementar** `appkey.ts`, o `export` do `apiKey`, o `appPost`; copiar o contrato (`cp ~/projects/OwlView/src/ts/contract.d.ts types/qtmediaplayer.d.ts` na worktree da Tarefa 1, conferido com `cmp`).
- [ ] **Step 4: Rodar e ver passar:** `npm run test:tools` e `npm run check` (o gerado igual ao `src/`, tipos, ESLint, I18N).
- [ ] **Step 5: Commit:** "O ⬇ App manda a chave do rule34 ao servidor do app".

### Task 6: ⬇ App em imagens e GIFs (ImageBoardHelper)

**Files:**
- Modify: `src/modal/media.ts` (`showImage`: mostra o ⬇ App), `src/post/app.ts` (`sendToApp`)
- Modify: `src/core/strings.ts` (`appNoReply` nas duas tabelas), `src/core/config.ts` (o comentário de `playerButton`)
- Modify: `src/header.txt` (`@version 2.4.0`), `CHANGELOG.md`, `CLAUDE.md` (a frase "Botões no ☰ de um post de vídeo")
- Test: `tools/smoke.js`

**Interfaces:**
- Consumes: `appPost` com a chave (Tarefa 5), `rawFileUrl()` (`src/post/download.ts`, já existe: o original de uma imagem, mesmo com a amostra na tela).
- Produces: no `showImage`, quando a primeira candidata carrega (o callback do `raceImage`, mesmo `seq`), `modal.appDlBtn.hidden = !(CFG.playerButton && CFG.appBridge)`; o ▶ e o ⚡ continuam escondidos.
- Produces: no `sendToApp('download')`, com o vídeo escondido (`modal.video.hidden`), o arquivo é `await rawFileUrl()`; se o `appDownload` devolve `false`, `flash(t('appNoReply'))` e nenhum intent. Textos: `appNoReply: 'The app didn’t answer'` / `'O app não respondeu'`.

- [ ] **Step 1: Os checks do `smoke` que falham** (na listagem do safebooru, depois de `downloads across posts`, com o post de imagem aberto): `GM_setValue('appToken', 'abc123')`, `CFG.appBridge` ligado pelo `__ibh.set('appBridge', true)`, e o `GM_xmlhttpRequest` trocado por um que guarda os pedidos a `127.0.0.1` e responde `202 {"ok":true,"id":1}` (e `404` aos `GET` de acompanhamento). Checks: `⬇ App on an image` (o botão visível), `app download sends the original` (o `url` do corpo não tem `/samples/` e é o `rawFileUrl()` do post), `no key off rule34` (o `post` do corpo não tem `apiKey`, mesmo com `GM_setValue('r34ApiKey', '&api_key=a&user_id=1')`). E, com `appBridge` desligado de novo, `no ⬇ App on an image without the server`.
- [ ] **Step 2: Rodar e ver falhar:** `npm run smoke` → os quatro checks novos falham (o botão nunca aparece numa imagem).
- [ ] **Step 3: Implementar** o `showImage`, o `sendToApp`, as strings, a versão, o `CHANGELOG.md` e o `CLAUDE.md`.
- [ ] **Step 4: Rodar e ver passar:** `npm run smoke` (o `smoke` inteiro verde, inclusive `app server off: no requests to 127.0.0.1`) e `npm run check`.
- [ ] **Step 5: Commit:** "2.4.0: ⬇ App em imagens e GIFs, com a chave do rule34".

### Fechamento

- [ ] OwlView: `docs/file-index.md` sem arquivo novo (confira), o `TODO.md` (o item "O download de um post de booru": a chave e o nome pelo id), o `done.md`; um commit sem mudar o app não sobe o `VERSION`.
- [ ] O `~/.config/gallery-dl/config.json` do Termux ganha `"filename": "{id}.{extension}"` em `extractor`, e o `"#"` diz que o nome é o do app; confira com o mesmo teste de `--no-download` da configuração (o arquivo sai `<id>.<ext>`).
- [ ] Os dois repositórios com a branch empurrada: OwlView com o Tests verde e o Build APK verde na branch (`gh workflow run build-apk.yml --ref feat/ibh-key-images`); o script com o Tests verde. Um PR em cada repositório; quem mescla é o usuário.
- [ ] No celular, depois de o usuário instalar: um ⬇ App numa imagem do rule34 sem as tags lidas chega como `<id>.jpg` em Pictures com as tags (o gallery-dl com a chave), e o log do app diz `rule34.xxx key saved`.
