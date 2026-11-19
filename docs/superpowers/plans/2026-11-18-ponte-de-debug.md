# Ponte de debug — plano de implementação

> **Para agentes:** use superpowers:subagent-driven-development (recomendado) ou superpowers:executing-plans, tarefa por tarefa. Os passos usam `- [ ]`.

**Objetivo:** rotas `/debug/*` no servidor do app de debug (porta 8746, token gravado pelo adb), para ler o estado, o log e a árvore de itens, e controlar o app por comandos e toques.

**Arquitetura:** o protocolo continua em TypeScript (`src/ts/bridge.mts` encaminha `/debug/*` para um módulo novo, `src/ts/debug.mts`); o C++ ganha o `DebugBridge` (um tipo de QML: estado, log, árvore, gestos, comandos), compilado com comportamento só com `MEDIAPLAYER_DEBUG_BRIDGE` e vazio no release; o `BridgeServer` recebe porta e token de debug do `main.cpp`.

**Tecnologias:** Qt 6.12 (Quick, Qml/QJSEngine), C++23, TypeScript 7 (tsc, ES2016), `node:test`, Qt Test.

**Spec:** `docs/superpowers/specs/2026-11-18-ponte-de-debug-design.md`

## Restrições globais

- Porta de debug **8746**; token lido de `files/debug-bridge.token` (Android: `QStandardPaths::AppDataLocation`; Termux: `$XDG_DATA_HOME/MediaPlayer/debug-bridge.token` ou o caminho dado a `--debug-bridge <path>`); token com menos de 16 caracteres não liga.
- A opção de CMake `MEDIAPLAYER_DEBUG_BRIDGE` (padrão OFF) só nos presets `android-debug`, `android-relwithdebinfo`, `pc-android-debug`, `pc-android-relwithdebinfo`, `termux`, `termux-max`, `termux-preview`; o projeto de testes a liga sempre.
- No release: nenhuma rota de debug responde (404), o `DebugBridge` existe só com propriedades e sinais, sem comportamento.
- Limites: log circular de **500** linhas; árvore com no máximo **2 000** itens (`truncated: true` quando passar); `ms` de gestos de **50 a 5 000** (padrão do `hold`: **800**); gesto novo antes do fim do anterior: **409**; árvore e gestos com a janela escondida: **409** `{ok:false, error:"the window isn't on screen"}`.
- Na fronteira C++/JS de debug os dados vão como **texto JSON** (o `DebugBridge` vive no motor do QML, o protocolo noutro `QJSEngine`; um `QJSValue` não atravessa motores).
- Estilo do projeto: Google style, clangd limpo, nenhum `reinterpret_cast`, QML tipado (qmllint compiler limpo), todo arquivo `src/<name>.cpp` com `Q_OBJECT` no header termina com `#include "moc_<name>.cpp"  // IWYU pragma: keep`; arquivos novos fora dos blocos unity.

## Foco da revisão

1. Token ausente, vazio ou curto no arquivo: a ponte não liga, e uma linha `bridge:` diz por quê (nunca liga com token vazio, o que deixaria tudo entrar).
2. App de release com a opção do Image Board Helper ligada: `/debug/*` responde 404, e `/v1/*` segue igual (os 113 casos do `npm test` intactos).
3. `GET /debug/log?since=` com `since` maior que a última sequência, negativo ou não numérico: lista vazia ou 400, nunca linhas repetidas.
4. Toque em `{objectName}` inexistente ou invisível: 404 com o nome, sem tocar em `(0,0)`.
5. O manipulador de log encadeado: o logcat continua recebendo tudo, e uma mensagem logada de dentro de uma rota de debug não trava (sem lock reentrante).

---

### Tarefa 1: o protocolo das rotas de debug (TypeScript)

**Arquivos:**
- Criar: `src/ts/debug.mts`, `src/ts/debug.test.mts`
- Modificar: `src/ts/bridge.mts` (`BridgeRequest.query`; `routeTo` encaminha `/debug/`), `src/ts/app.d.ts` (`DebugApp`, `BridgeApp.debug`), `src/ts/tsconfig.build.json` (`files` com `debug.mts`), `src/ts/package.json` (`test` roda os dois arquivos), `src/ts/dist/` (rebuild), `CMakeLists.txt` e `tests/CMakeLists.txt` (as duas listas de recursos ganham `dist/debug.mjs`)

**Interfaces:**
- Produz, em `app.d.ts`:
  ```ts
  interface DebugApp {
    state(): string            // JSON: {thumbs, memory, screen}
    log(since: number): string // JSON: {lines: [{seq, time, text}], last}
    tree(): string             // JSON: {items: [...], truncated} ou {hidden: true}
    gesture(kind: 'tap' | 'hold' | 'drag', x1: number, y1: number, x2: number, y2: number, ms: number): string
                               // JSON: {endsInMs} | {busy: true} | {hidden: true}
    find(objectName: string): string // JSON: {x, y} do centro | {missing: true}
    command(name: string, args: string): string // JSON: {done: true} | {error}
  }
  interface BridgeApp { …; debug?: DebugApp | null }
  ```
- Produz, em `bridge.mts`: `BridgeRequest.query: string` (o que vem depois de `?`, sem `#`).
- Produz, em `debug.mts`: `export function routeDebug(request: BridgeRequest, get: boolean, debug: DebugApp): Reply`.

- [ ] **Passo 1: os testes falham** — `debug.test.mts` com uma `DebugApp` falsa (devolve JSON fixo), chamando `route()` de `bridge.mts` com token certo:
  - `GET /debug/state` → 200, `ok: true` e o objeto da fachada.
  - `GET /debug/log?since=7` chama `log(7)`; `since=abc` e `since=-1` → 400; sem `since` → `log(0)`.
  - `GET /debug/tree` com a fachada devolvendo `{hidden: true}` → 409, `error: "the window isn't on screen"`.
  - `POST /debug/tap {"x":10,"y":20}` → `gesture('tap',10,20,10,20,0)` e 202 com `endsInMs`; `{"objectName":"go"}` usa `find('go')` e toca no centro; `find` → `{missing:true}` → 404 `no visible item go`.
  - `POST /debug/hold` sem `ms` usa 800; `ms: 6000` → 400; `drag` exige `x1,y1,x2,y2`.
  - fachada `{busy:true}` → 409.
  - `POST /debug/command {"name":"x","args":{}}` → `command('x','{}')`; `{error}` da fachada → 400 com o texto; nome fora da lista (`home, drawer, showTab, scrollTo, play, redoThumbs, setPreference`) → 400 sem chamar a fachada.
  - Sem `app.debug` (ou `null`): `/debug/state` → 404 `no such route` (o release).
  - Sem token: `/debug/state` → 401 (o token vale antes da rota).
- [ ] **Passo 2:** `npm test` em `src/ts` — os novos falham, os 113 antigos passam.
- [ ] **Passo 3:** implementar `routeDebug` em `debug.mts` (validação como `queue()` faz: `fromUtf8`, `JSON.parse`, campos numéricos finitos), o `query` no parser de `bridge.mts` e o encaminhamento em `routeTo` (`path.indexOf('/debug/') === 0` e `app.debug` presente). Respostas de debug saem pelo mesmo `jsonReply`/`failure`, com `BridgeEvent` `'status'`.
- [ ] **Passo 4:** `npm run check && npm test && npm run build` — tudo passa; `dist/debug.mjs` existe e `dist/bridge.mjs` o importa (`./debug.mjs`).
- [ ] **Passo 5:** commit (`src/ts/*`, `src/ts/dist/*`, as duas listas de recursos).

### Tarefa 2: o log em memória

**Arquivos:**
- Criar: `src/debuglog.h`, `src/debuglog.cpp`, `tests/tst_debuglog.cpp`
- Modificar: `tests/CMakeLists.txt` (`add_qt_test(debuglog …)`)

**Interfaces:**
- Produz:
  ```cpp
  namespace debuglog {
  struct Line { qint64 seq; QString time; QString text; };  // time "HH:mm:ss.zzz"
  void install(int capacity = 500);       // encadeia o manipulador anterior; idempotente
  QList<Line> since(qint64 seq);          // as de seq maior, mais antigas primeiro
  qint64 last();                          // a maior seq; 0 sem nenhuma
  }
  ```
- [ ] **Passo 1: os testes falham** — `install(3)`; quatro `qInfo` → `since(0)` tem as 3 últimas, seqs 2,3,4; `since(3)` só a 4; `since(99)` vazio; `last()==4`; o manipulador anterior (um de teste) recebeu as 4; um `qInfo` de dentro do manipulador anterior não trava.
- [ ] **Passo 2:** rodar `tst_debuglog` — falha.
- [ ] **Passo 3:** implementar (fila circular sob um `QMutex` não segurado ao chamar o manipulador anterior).
- [ ] **Passo 4:** passa.
- [ ] **Passo 5:** commit.

### Tarefa 3: o estado da fila de miniaturas

**Arquivos:**
- Modificar: `src/thumbservice.h`, `src/thumbservice.cpp` (o `watch()` passa a usar o novo método), `tests/stubs/thumbservice_stub.cpp`

**Interfaces:**
- Produz:
  ```cpp
  struct QueueState { int waiting = 0, onScreen = 0, probes = 0, decoderLent = 0,
                      answersOpen = 0; QString making; qint64 makingForMs = 0; };
  ThumbService::QueueState ThumbService::queueState() const;
  ```
- [ ] **Passo 1:** o stub devolve um `QueueState` vazio (os testes que linkam o stub continuam compilando).
- [ ] **Passo 2:** implementar no real com os mesmos números que o `watch()` loga; o `watch()` monta a linha a partir dele (a linha não muda).
- [ ] **Passo 3:** compilar os testes (`tests`, preset `ci` na nuvem) — os existentes passam.
- [ ] **Passo 4:** commit.

### Tarefa 4: o `DebugBridge` (estado, árvore, gestos, comandos)

**Arquivos:**
- Criar: `src/debugbridge.h`, `src/debugbridge.cpp` (com comportamento), `src/debugbridge_off.cpp` (release: corpos vazios)
- Modificar: `CMakeLists.txt` (opção `MEDIAPLAYER_DEBUG_BRIDGE`: compila `debugbridge.cpp` + `debuglog.cpp` e define `MEDIAPLAYER_DEBUG_BRIDGE`, senão `debugbridge_off.cpp`), `tests/CMakeLists.txt` (o `AppTypes` com `debugbridge.cpp` e `debuglog.cpp`)
- Testar: `tests/tst_ui_debugbridge.cpp`

**Interfaces:**
- Consome: `debuglog::since/last` (Tarefa 2), `ThumbService::queueState()` (Tarefa 3), `PlayerSession::playOutside`, `MediaLists::showTab`, `ThumbLevel::redoAll`, `Preferences::instance()`.
- Produz (`QML_ELEMENT`, em `io.qt.filenameprovider`):
  ```cpp
  class DebugBridge : public QObject {
    Q_PROPERTY(QQuickWindow* window …)          // a janela do app
    Q_PROPERTY(PlayerSession* session …)
    Q_PROPERTY(MediaLists* lists …)
    Q_PROPERTY(bool homeShown …) Q_PROPERTY(QString homeTab …) Q_PROPERTY(QString drawer …)  // o Main.qml liga
   public:
    static bool available();                    // false no release
    Q_INVOKABLE QString state() const;          // e os demais da DebugApp da Tarefa 1, mesmos nomes
    Q_INVOKABLE QString log(double since) const;
    Q_INVOKABLE QString tree() const;
    Q_INVOKABLE QString gesture(const QString& kind, double x1, double y1, double x2, double y2, int ms);
    Q_INVOKABLE QString find(const QString& objectName) const;
    Q_INVOKABLE QString command(const QString& name, const QString& args);
   signals:
    void homeRequested(QString tab);            // o Main.qml mostra a Home nessa aba
    void drawerRequested(QString which);        // "playlist" | "browser" | "settings" | "" (fecha)
  };
  ```
- Memória: `VmRSS` e `VmSwap` de `/proc/self/status` (kB).
- Árvore: percorre `window->contentItem()` em profundidade; entra `isVisible() && opacity() > 0 &&` retângulo em cena que cruza a janela; campos `type` (nome do tipo QML se houver, senão `className()`), `objectName`, `name` (`Accessible.name` se houver), `text` (a propriedade, se houver), `x,y,w,h` (cena) e `depth`.
- Gestos: agendados por `QTimer`, eventos entregues à `window` (a forma de injetar, mouse ou toque, fica com quem constrói: a que os testes da Tarefa 4 provarem); `drag` em passos de no máximo 16 px.
- Janela escondida: `!window || !window->isExposed()` → `{hidden: true}`.

- [ ] **Passo 1: os testes falham** — `tst_ui_debugbridge` carrega pelo `UiHarness` um QML com um `Button` (`objectName: "go"`) e uma `ListView` de 50 itens (`objectName: "list"`), e um `DebugBridge` com `window` = a janela do harness:
  - `tree()` tem um item `objectName == "go"` com `w > 0`, e `truncated == false`.
  - `find("go")` dá o centro do botão; `gesture("tap", x, y, x, y, 0)` → `endsInMs` ≥ 0 e, com `QTRY_COMPARE`, o botão foi clicado.
  - `gesture("drag", 100, 600, 100, 200, 300)` → a `contentY` da lista cresce.
  - um segundo `gesture` antes do fim → `{"busy":true}`.
  - `command("scrollTo", "{\"objectName\":\"list\",\"index\":40}")` → o item 40 fica visível.
  - `command("home", "{\"tab\":\"folders\"}")` emite `homeRequested("folders")`; `command("nope","{}")` → `{"error":…}`.
  - `state()` tem `memory.rssKb > 0`.
  - com a janela escondida (`window->hide()`), `tree()` e `gesture` → `{"hidden":true}`.
- [ ] **Passo 2:** rodar — falha.
- [ ] **Passo 3:** implementar `debugbridge.cpp`; `debugbridge_off.cpp` com `available() == false` e invokables que devolvem `"{}"`.
- [ ] **Passo 4:** passa (na nuvem: `gh workflow run tests.yml --ref <branch>`).
- [ ] **Passo 5:** commit.

### Tarefa 5: o servidor liga a ponte (porta, token, fachada)

**Arquivos:**
- Modificar: `src/bridgeserver.{h,cpp}`, `src/scriptbridge.{h,cpp}`, `src/main.cpp`, `CMakePresets.json`
- Testar: `tests/tst_debugbridge.cpp` (novo, sockets, como o `tst_scriptbridge`)

**Interfaces:**
- Produz:
  ```cpp
  // bridgeserver.h
  static void setDebugOverride(quint16 port, const QString& token);  // main.cpp, antes do QML
  static bool debugOverride();
  // scriptbridge.h
  Q_PROPERTY(DebugBridge* debug READ debug WRITE setDebug NOTIFY debugChanged FINAL)
  ```
- Com override: `update()` liga mesmo com `scriptBridge` desligado, escuta na porta do override, compara com o token do override, sobe o `BridgeService` (a notificação diz "Debug bridge"). A fachada do `ScriptBridge` expõe `debug` ao JS só quando `DebugBridge::available()` e há override.
- `main.cpp` (só com `MEDIAPLAYER_DEBUG_BRIDGE`): opção `--debug-bridge [path]`; lê o token do arquivo (Restrições globais); token ausente/curto → `qWarning("bridge: debug bridge off: <motivo>")` e nada liga.

- [ ] **Passo 1: os testes falham** — `tst_debugbridge`: `setDebugOverride(0, "0123456789abcdef")` com `Preferences::scriptBridge` desligado; o servidor escuta; `GET /debug/state` com o token → 200; com outro token → 401; `GET /v1/status` → 200; sem override → não escuta.
- [ ] **Passo 2:** rodar — falha.
- [ ] **Passo 3:** implementar; presets da opção (Restrições globais).
- [ ] **Passo 4:** passa; `tst_scriptbridge` intacto.
- [ ] **Passo 5:** commit.

### Tarefa 6: o `Main.qml` e a documentação

**Arquivos:**
- Modificar: `MediaPlayer/Main.qml` (um `DebugBridge { id: debugBridge }` com `window`, `session`, `lists`, `homeShown`, `homeTab`, `drawer` ligados; `ScriptBridge { debug: debugBridge }`; `Connections` para `homeRequested` → `showHome()` na aba e `drawerRequested` → `showPlaylist()`/`showBrowser()`/as Configurações/fechar), `CLAUDE.md` (seção curta na do Image Board Helper: ligar, porta, `curl`), `src/CLAUDE.md` (o `DebugBridge`), `TODO.md` ("Testar no celular": o roteiro abaixo)
- [ ] **Passo 1:** ligar no `Main.qml`; qmllint limpo (compiler) no `Build APK`.
- [ ] **Passo 2:** no celular, com o app de debug de um `./buildApk.py -D` local (o `-X` está quebrado até a Tarefa 8, e o `--cloud -X` chega na Tarefa 7): `adb shell run-as com.example.qtmediaplayer.debug sh -c 'echo <token> > files/debug-bridge.token'`, `am start -S … --es devArgs "--debug-bridge"`, `curl … /debug/state`, `/debug/tree`, `POST /debug/command {"name":"drawer","args":{"which":"playlist"}}`, `POST /debug/tap {objectName}`.
- [ ] **Passo 3:** commit.

## Depois da ponte (pedidos do usuário de 2026-11-18, nesta ordem)

O usuário: "depois porta o app de debug pra nuvem e conserta o -X". Hoje o `Build APK` da nuvem gera só o app normal, e a ponte só existe no app de debug: sem isto, cada versão dela pede um build no celular (lento, esquenta, risco de o lmkd matar o Termux). O scrub da Home ("só o último scrub fica guardado") vem depois destas.

### Tarefa 7: o app de debug no build da nuvem

**Arquivos:**
- Modificar: `.github/workflows/build-apk.yml` (entrada `variant`: `release` (padrão) ou `debug`; com `debug`, o preset de nuvem do app depurável e o artifact `MediaPlayerApp-debug-unsigned`; ccache e vcpkg com chave própria por variante), `CMakePresets.json` (preset `android-ci-relwithdebinfo`: o `android-ci-max` como `android-relwithdebinfo` é para o `android`, com `MEDIAPLAYER_DEBUG_BRIDGE` ligado), `buildapk/cloud.py` e `buildapk/cli.py` (`--cloud -X` pede e baixa a variante de debug, assina com a `~/.android/debug.keystore` do Termux e instala `com.example.qtmediaplayer.debug`; hoje o `cli.py:242` recusa `-X` com `--cloud`), `buildapk/tests/` (o caso novo da linha de comando)
- [ ] **Passo 1: o teste falha** — em `buildapk/tests`: `--cloud -X` deixa de ser recusado e escolhe a variante `debug` e o artifact `MediaPlayerApp-debug-unsigned`.
- [ ] **Passo 2:** rodar `python3 -m unittest discover -s buildapk/tests -t .` — falha.
- [ ] **Passo 3:** implementar o workflow, o preset e o `--cloud -X`; recompilar o ELF (`python3 buildapk/build_elf.py`, regra do projeto).
- [ ] **Passo 4:** os testes do `buildapk` passam; `gh workflow run build-apk.yml --ref <branch> -f variant=debug` gera o artifact; `./buildApk.py --cloud -X` instala o app de debug.
- [ ] **Passo 5:** commit.

### Tarefa 8: consertar o `-X`

O usuário disse que o `-X` (`--rel-with-deb-info`, preset `android-relwithdebinfo`, `build-relwithdebinfo/`) está quebrado; não há log dele em `logs/`, então o defeito ainda não é conhecido.
- [ ] **Passo 1: reproduzir** — `./buildApk.py -X` (nativo, `-j 3`, com o `MemAvailable` conferido antes) e guardar o log; ou, se a Tarefa 7 já tiver o preset na nuvem, `--cloud -X` primeiro, que não esquenta o celular.
- [ ] **Passo 2:** achar a causa pelo log (systematic-debugging) e escrever o teste que a prende (em `buildapk/tests`, se for do script; senão o build da nuvem com a variante de debug é o teste).
- [ ] **Passo 3:** corrigir; o teste passa; o `-X` instala e abre o app de debug.
- [ ] **Passo 4:** commit.
