# A janela de log e os dois servidores: plano de construção

> **Para quem continuar:** use superpowers:executing-plans (ou superpowers:subagent-driven-development) para seguir este plano tarefa por tarefa. Cada passo tem uma caixa (`- [ ]`); marque `- [x]` ao concluir e anote no fim da tarefa o commit e a execução da nuvem que a provaram. O progresso das oito partes também fica no alto do desenho.

**Objetivo:** o log do app pelo `owl::log` (templates, nível em tempo de execução, sem macros), uma janela de log com caixa de comandos nos três apps, o servidor dos agentes separado do servidor do IBH (portas dinâmicas, notificações, descoberta pelo adb/`rish`, aprovação de conexões) e o IBH configurado sozinho pela página em branco do app.

**Arquitetura:** um `Logger` do Qt irmão do `owl::log` no owl-stl (`include/owl/external/qt/log/`, só headers); no OwlView, um `AppLog` dono dele, com o arquivo e um `Ring` como destinos; uma `AppCommands` única para a janela e para o servidor dos agentes; dois servidores com objeto, motor de JavaScript, porta, token, serviço Android e janela próprios.

**Tecnologia:** C++23 (clang 23), Qt 6.12.1 (Quick, Network, Test), Kotlin (serviços Android), TypeScript (`src/ts` do app, `src/` do script), owl-stl pelo port `ports/owl` do vcpkg.

**Desenho:** `docs/superpowers/specs/2026-12-14-janela-de-log-design.md` (vale mais que este plano; um conflito se resolve por ele).

## Restrições de todo o plano

- O owl-stl não compila nem procura o Qt: `include/owl/external/qt/` é só de headers, e os testes dela ficam no OwlView.
- Nenhum `qDebug`/`qInfo`/`qWarning`/`qCritical`/`qFatal` nem `Q_LOGGING_CATEGORY` no código de `src/` depois da Tarefa 2.
- Nada de disco na thread da tela; `owl::core::Mutex` com `OWL_GUARDED_BY` em dado partilhado; nenhum `reinterpret_cast`.
- QML fortemente tipado, estilo Material, nenhum preto puro; texto novo em inglês com `qsTr` e traduzido no `.ts`.
- Endereços só em `src/core/addresses.h`; as portas fixas 8745/8746/8747 saem na Tarefa 5.
- Os servidores escutam só em `127.0.0.1`, nunca mandam cabeçalhos CORS, e a única rota sem token é `GET /` do IBH e os pedidos de conexão.
- O token nunca entra no log, no arquivo da porta nem numa resposta além das que o desenho diz.
- O contrato (`types/qtmediaplayer.d.ts` do script) é copiado byte a byte em `src/ts/contract.d.ts`; muda nos dois repositórios juntos.
- Cada tarefa do OwlView sobe o patch do `VERSION` e passa nos Tests, no X11 e no Build APK da nuvem antes da seguinte; testes de tela pelo Qt Test (regra do usuário).

## Foco da revisão

1. **Uma linha logada de dentro de um destino** (o arquivo que não abre dá um aviso): o app não pode travar na trava do `Logger`. Teste na Tarefa 1.
2. **Milhares de linhas em segundos** com a janela aberta: a lista não pode engasgar nem a tela travar. Teste na Tarefa 4 (lote de 5000).
3. **A porta salva ocupada por outro programa** na abertura: o servidor escuta em outra e a salva. Teste na Tarefa 5.
4. **Um site no Firefox mandando um pedido ao servidor dos agentes:** recusado pela marca do navegador (`Origin`/`Sec-Fetch-*`), mesmo num pedido de conexão. Teste na Tarefa 6.
5. **Um código de pareamento repetido ou tentado muitas vezes:** 401, e a sexta tentativa no minuto recusada. Teste na Tarefa 8.

---

### Tarefa 1: o log para o Qt no owl-stl

**Arquivos (owl-stl):**
- Criar: `include/owl/log/format.h` (o `Format<Args...>` e o `kMessageSize` saem do `logger.h`, que o inclui)
- Criar: `include/owl/external/qt/log/{logger.h,category.h,format.h,bridge.h,ring.h,fanout.h}`
- Modificar: `include/owl/log/logger.h`, `src/log/headers.cpp`, `CMakeLists.txt` e `vcpkg.json` (versão 0.8.0), `CLAUDE.md` do owl-stl (a pasta nova)

**Arquivos (OwlView, só o teste):**
- Criar: `tests/tst_owlqtlog.cpp`; Modificar: `tests/CMakeLists.txt`, `ports/owl/portfile.cmake` e `ports/owl/vcpkg.json` (REF, SHA512, versão)

**Interfaces produzidas** (namespace `owl::external::qt::log`):
- `struct Record { owl::log::Level level; QString message; QString category; std::source_location where; QDateTime time; };`
- `using Sink = owl::HDelegate<void(const Record&)>;`
- `class Category { public: constexpr explicit Category(std::string_view name); std::string_view name() const; void set_level(std::optional<owl::log::Level>); std::optional<owl::log::Level> level() const; };` (o nível opcional e atômico; vazio = o do `Logger`)
- `class Logger { public: explicit Logger(owl::log::Build, Sink = {}); void set_enabled(bool); bool enabled() const; void set_level(owl::log::Level); owl::log::Level level() const; void set_sink(Sink); bool wants(const Category&, owl::log::Level) const; template<class... A> void write(const Category&, owl::log::Level, owl::log::Format<std::type_identity_t<A>...>, A&&...) const; template<class... A> void trace/debug/info/warning/error(const Category&, owl::log::Format<std::type_identity_t<A>...>, A&&...) const; void forward(const Category&, owl::log::Level, QString message, std::source_location) const; };`
- `std::formatter` para `QString`, `QStringView`, `QByteArray`, `QUrl`, `QLatin1StringView` (em `format.h`).
- `class Ring { public: explicit Ring(qsizetype capacity); struct Line { qint64 seq; Record record; }; void add(const Record&); QList<Line> since(qint64 seq) const; qint64 last() const; void set_notify(owl::HDelegate<void()>); Sink sink(); };`
- `class Fanout { public: template<std::size_t N> explicit Fanout(std::array<Sink, N>); Sink sink(); };` (forma livre; o desenho deixa ao construtor)
- `class QtBridge { public: QtBridge(Logger&, owl::HDelegate<void()> beforeFatal = {}); ~QtBridge(); };` (instala o handler; o de antes recebe toda linha; uma mensagem vinda de dentro de um destino vai só ao de antes)

- [x] **Passo 1:** separar o `Format` em `include/owl/log/format.h`; o `src/log/headers.cpp` inclui o `format.h` sozinho e o `logger.h` sozinho. Rodar `cmake --build` do owl-stl: compila sem aviso.
- [x] **Passo 2:** escrever `tests/tst_owlqtlog.cpp` no OwlView com estes casos (falham por faltar o header):
  - `infoReachesTheSink`: `log.info(kCat, "{} de {}", QString("a"), QUrl("file:///b"))` → um `Record` com `message == "a de file:///b"`, `level == kInfo`, `category == "owl.test"`, `where.line()` da chamada.
  - `levelAndCategoryChangeAtRunTime`: abaixo do nível nada chega; `kCat.set_level(kDebug)` faz o `debug` dela chegar com o `Logger` em `info`; `set_enabled(false)` cala tudo; de outra thread também.
  - `badFormatDoesNotCompile`: um `requires` que confere que `log.info(kCat, "{}")` sem argumento não é chamável.
  - `bridgeForwardsQtMessages`: um `qWarning()` vindo do Qt chega como `kWarning`, e o handler de antes (um de teste) também o recebe; abaixo do nível, só o de antes.
  - `sinkThatWarnsDoesNotDeadlock`: um destino que dá `qWarning` dentro dele termina, e a linha dele chega só ao handler de antes.
  - `fatalCallsBeforeFatal`: com um handler de antes que não aborta, um `QtFatalMsg` chama o `beforeFatal` antes de voltar.
  - `ringKeepsTheLastN`: capacidade 3, 5 linhas → `since(0)` devolve as seq 3, 4, 5 em ordem; `last() == 5`; o aviso é chamado a cada linha.
  - `destructorRestoresTheHandler`.
- [x] **Passo 3:** rodar `ctest -R owlqtlog` (na nuvem pelo Tests, ou local num build com o Qt de desktop): falha por faltar `owl/external/qt/log/logger.h`.
- [x] **Passo 4:** escrever os headers de `include/owl/external/qt/log/` com as interfaces acima. A mensagem é formatada no buffer da pilha (`owl::log::kMessageSize`, cortada como o original) e vira `QString::fromUtf8` uma vez. A ponte guarda o `QtBridge` num ponteiro estático (exigência da API do Qt, comentado) e marca por `thread_local` que está dentro de um destino.
- [x] **Passo 5:** rodar o teste: passa. Subir o owl-stl a 0.8.0, PR no owl-stl, e no OwlView apontar o port para o commit novo (REF, SHA512, versão), com o teste novo no `tests/CMakeLists.txt`.
- [x] **Passo 6:** commits nos dois repositórios; o Tests da nuvem verde na branch do OwlView.

**Feito:** owl-stl `8b7e6f6` (0.8.0, PR #4); OwlView `436377f`. Tests verde na `main` `f9c0d04` (49247016376).

### Tarefa 2: o log do app

**Arquivos:** Criar `src/core/log/{applog.h,applog.cpp,categories.h,log.h}`; Modificar `src/core/logfile.{h,cpp}` (vira destino), `src/main.cpp`, `src/core/preferences.{h,cpp}` (`logLevel`), os 18 arquivos com macros, `src/connection/bridge/debugbridge.cpp` (`/debug/log` lê o `Ring`), `CMakeLists.txt` (a checagem), `CLAUDE.md` (a regra), `VERSION`; Apagar `src/core/debuglog.{h,cpp}`; Testes: `tests/tst_applog.cpp`, `tests/tst_ui_debugbridge.cpp` continua verde.

**Interfaces:**
- Consome: a Tarefa 1 inteira.
- Produz: `owl::core::log::AppLog& owl::core::log::app();` (o único, criado no `main`); `AppLog::logger()`, `AppLog::ring()`; as funções `owl::core::log::trace/debug/info/warning/error(const Category&, Format, args...)`; as constantes `kApp`, `kLibrary`, `kMedia`, `kStorage`, `kJobs`, `kConnection`, `kIbh` (`owl.bridge.ibh`), `kAgent` (`owl.bridge.agent`), `kIbhScript` (`owl.ibh.script`), uma por pasta de `src/` que loga, em `categories.h`; `Preferences::logLevel` (`QString`, `debug|info|warning|error`, padrão pelo `kBuild`).

- [x] **Passo 1:** `tests/tst_applog.cpp`: uma linha logada chega ao arquivo (`10:05:07.042 [WARN] owl.test: texto`, o formato de hoje) e ao `Ring`; mudar `Preferences::logLevel` muda o nível na hora; o `/debug/log` responde do `Ring` com `seq`, `time`, `text` como hoje. Rodar: falha.
- [x] **Passo 2:** o `AppLog` (dono do `Logger`, do `QtBridge`, do `Ring(2000)` e do `Fanout` com o arquivo e o `Ring`), criado no `main.cpp` no lugar do `debuglog::install()`; o `logfile` como destino, ainda com a thread dele; o `beforeFatal` é o `logfile::flush()`.
- [x] **Passo 3:** trocar as 71 chamadas dos macros pelos templates, com a categoria da pasta; o `qFatal` vira `error` seguido do que vinha depois. `grep -rn "qDebug\|qInfo\|qWarning\|qCritical\|qFatal\|Q_LOGGING_CATEGORY" src` não imprime nada.
- [x] **Passo 4:** a checagem no configure (`cmake/nologmacros.cmake`, chamada pelo `CMakeLists.txt`): para com o arquivo e a linha se achar um dos macros em `src/`. A regra no `CLAUDE.md`, em "Regras de código".
- [x] **Passo 5:** subir o `VERSION`; push; Tests, X11 e Build APK verdes.

**Feito:** OwlView `c141ccf`, com o build de release consertado no `1e751a1` (PR #42) e os testes no `4f5685c` (PR #51). `main` `f9c0d04`: Tests 49247016376, X11 49247016378, Build APK 49247016381.

### Tarefa 3: os comandos

**Arquivos:** Criar `src/core/commands/appcommands.{h,cpp}`; Modificar `src/connection/bridge/debugbridge.{h,cpp}` (o `kCommands` sai; `command()` chama a `AppCommands`), `VERSION`; Teste: `tests/tst_appcommands.cpp`.

**Interfaces:** Produz `class AppCommands : public QObject` (`QML_ELEMENT`) com `Q_INVOKABLE QString run(const QString& line)` (a linha digitada) e `QString run(const QString& name, const QJsonObject& args)` (o que o servidor recebe), `QStringList names() const`, `QStringList complete(const QString& prefix) const`, e o sinal `void filterRequested(const QString&)` / `void clearRequested()` para a janela. Os sete comandos movidos respondem como antes.

- [x] **Passo 1:** `tests/tst_appcommands.cpp`: `showTab tab=files` vira `("showTab", {"tab":"files"})`; `play url="a b"` guarda o espaço; `a=b=c` vira `{"a":"b=c"}`; nome desconhecido responde "unknown command" e os parecidos; `level warning` muda `Preferences::logLevel`; `log off` desliga o `Logger` e `log on` liga; `clear` e `filter x` emitem os sinais; `help` lista todos. Rodar: falha.
- [x] **Passo 2:** a `AppCommands`, com a tabela de comandos como dado (`std::array` de nome, ajuda e ponteiro de função), os sete da ponte e os cinco do log; cada comando e a resposta entram no log (`> showTab tab=files`).
- [x] **Passo 3:** a `DebugBridge::command()` passa a chamá-la; `tst_appcommands` e `tst_ui_debugbridge` verdes; `VERSION`, push, nuvem verde.

**Feito:** OwlView `6631a9e`: X11 49248624589 e Tests 49248687893 verdes; na `main` desde o `fbdeea5` (Tests 49256783076, X11 49256782866, Build APK 49256782890).

### Tarefa 4: a janela de log

**Arquivos:** Criar `src/presentation/log/logmodel.{h,cpp}`, `MediaPlayer/LogWindow.qml`, `MediaPlayer/LogView.qml` (a lista, reaproveitada na Tarefa 7); Modificar `src/presentation/style/drawwindows.{h,cpp}` (`DrawLogWindow`), `MediaPlayer/SettingsPanel.qml` e as abas (a aba "Log"), `MediaPlayer/CMakeLists.txt`, `i18n/qtmediaplayer_pt_BR.ts`, `VERSION`; Testes: `tests/tst_logmodel.cpp`, `tests/tst_ui_logwindow.cpp`.

**Interfaces:** Produz `class LogModel : public QAbstractListModel` (`QML_ELEMENT`): papéis `seq`, `time`, `level` (enum `LogModel::Level`), `category`, `message`; propriedades `minimumLevel`, `textFilter`, `categoryFilter` (para a Tarefa 7), `following`; `Q_INVOKABLE QString copyShown() const`; `Q_INVOKABLE QString run(const QString& line)` (passa à `AppCommands`). As linhas chegam em lotes por `QMetaObject::invokeMethod(…, Qt::QueuedConnection)`.

- [x] **Passo 1:** `tst_logmodel`: os filtros de gravidade, texto e categoria; `following`; um lote de 5000 linhas chega inteiro e em ordem, e a capacidade do `Ring` limita o modelo. Rodar: falha.
- [x] **Passo 2:** o `LogModel`. Rodar: passa.
- [ ] **Passo 3:** `tst_ui_logwindow`: abre pela aba Log das Configurações (um toque de verdade); tocar no chip Warning esconde as linhas Info; digitar `level warning` e Enter faz um `info` seguinte não aparecer na janela nem no arquivo; a seta para cima traz o último comando; Copiar põe as linhas mostradas na área de transferência. Rodar: falha.
- [ ] **Passo 4:** a `DrawLogWindow`, a `LogView.qml`, a `LogWindow.qml` e a aba. Traduzir os textos (`lupdate`, `lrelease` com "0 unfinished"). Rodar: passa.
- [ ] **Passo 5:** `VERSION`, push, nuvem verde (o `qmllint` sem achado).

### Tarefa 5: os dois servidores separados

**Arquivos:** Criar `src/connection/agent/agentserver.{h,cpp}`, `src/ts/http.mts` (o que os dois protocolos dividem), `src/ts/agent.mts`, `android/src/com/rocha/owlview/AgentService.kt`; Modificar `src/connection/bridge/bridgeserver.{h,cpp}` e `scriptbridge.{h,cpp}` (só o IBH), `src/ts/bridge.mts` e `debug.mts`, `src/core/addresses.h` (saem as portas fixas), `src/core/preferences.{h,cpp}` (`agentServer`, `agentToken`, `bridgePort`, `agentPort`), `src/core/devoptions.cpp` (`--debug-bridge` liga o `AgentServer`), `android/src/com/rocha/owlview/BridgeService.kt` (o botão Desligar servidor), `android/AndroidManifest.xml`, `MediaPlayer/UiMain.qml`, `VERSION`; Testes: `tests/tst_agentserver.cpp`, `src/ts` (`npm test`), `tst_ui_debugbridge`.

**Interfaces:** Produz `class AgentServer : public QObject` (`QML_ELEMENT`): `listening`, `port`, `error`, `token`, `clients` (Tarefa 6); `BridgeServer` com `port` dinâmica. `quint16 listenOnSavedPort(QTcpServer&, quint16 saved)` (em `src/connection/serverport.{h,cpp}`): tenta a salva, senão a 0, e devolve a que ficou.

- [ ] **Passo 1:** testes: `serverport` (salva livre → a mesma; ocupada por um `QTcpServer` de teste → outra, diferente de 0; sem salva → uma escolhida pelo sistema); `tst_agentserver`: `/debug/state` com o token dos agentes responde, com o do IBH dá 401; o do IBH dá 404 em `/debug/*`; desligar um não derruba o outro; os dois nunca na mesma porta; cada pedido vira uma linha na categoria do servidor, sem o token. `npm test` do `src/ts` com os protocolos separados. Rodar: falham.
- [ ] **Passo 2:** o `http.mts` comum, o `agent.mts`, o `bridge.mts` sem a superfície debug; `npm run build` gera o `dist/` (commitado).
- [ ] **Passo 3:** o `AgentServer` (motor e ouvinte próprios), as portas dinâmicas nos dois, as categorias de log, as preferências; o `addresses.h` sem as portas fixas.
- [ ] **Passo 4:** o `AgentService.kt` (canal e notificação próprios: endereço, clientes, Abrir o log, Desligar servidor, Fechar app) e o Desligar servidor no `BridgeService`; cada Desligar chama o C++ pelo JNI e desliga só o seu servidor. Teste do lado C++ do Desligar.
- [ ] **Passo 5:** rodar todos os testes: passam. `VERSION`, push, nuvem verde.

### Tarefa 6: os agentes se conectarem sozinhos

**Arquivos:** Criar `src/connection/agent/agentdiscovery.{h,cpp}` (o texto do `dumpsys` e o arquivo da porta), `src/connection/approval/connectionrequests.{h,cpp}`, `android/src/com/rocha/owlview/AgentSwitchReceiver.kt`; Modificar `AgentService.kt` e `BridgeService.kt` (`dump()`), `AppAccess.kt` (o Shizuku grava o arquivo), `AndroidManifest.xml` (o receptor com `android:permission="android.permission.DUMP"`), `src/ts/agent.mts` e `bridge.mts` (`/debug/connect`, `/v1/connect`), `buildmcp/server.py` e os testes dele (`agent_server`), `CLAUDE.md` (a receita nova), `VERSION`; Testes: `tests/tst_agentdiscovery.cpp`, `tests/tst_connectionrequests.cpp`, `buildmcp/tests`.

**Interfaces:** Produz `QString dumpText(const ServerState& agent, const ServerState& ibh)` (`agent 127.0.0.1:<porta> token=<t>` e `ibh 127.0.0.1:<porta>`, sem o token do IBH; vazio sem servidor); `class ConnectionRequests : public QObject` com `Q_INVOKABLE void approve(int)`, `Q_INVOKABLE void block(int)`, `Q_INVOKABLE void revoke(const QString& name)`, o modelo dos clientes aprovados e o sinal `requested(int id, QString name)` que a notificação mostra; ferramenta `agent_server(package: str) -> {address, token}` no `buildmcp`.

- [ ] **Passo 1:** testes: o `dumpText` (os dois, só um, nenhum; o token do IBH nunca aparece); a aprovação (pendente até Aprovar, que devolve o token do cliente uma vez, ou Bloquear; vence em 2 min; um segundo pedido com um pendente é recusado; Bloquear recusa o nome por 10 min; o sexto pedido no minuto é recusado sem aviso; token revogado dá 401); um pedido com `Origin` ou `Sec-Fetch-Site` é recusado nos dois servidores; o `agent_server` com um adb falso (e com o `rish` falso, sem adb). Rodar: falham.
- [ ] **Passo 2:** o `dumpText` e o `dump()` dos dois serviços; o arquivo da porta (`/data/local/tmp/owlview/<pacote>.json`, só portas) gravado pelo Shizuku quando ele roda, apagado quando o servidor desliga.
- [ ] **Passo 3:** o receptor `AGENT_SERVER` (`on`/`off`, só com `DUMP`); os pedidos de conexão, a notificação de Aprovar e Bloquear e os tokens por cliente.
- [ ] **Passo 4:** a ferramenta `agent_server` (porta do arquivo; liga pelo aviso; token pelo `dumpsys`, pelo adb do maestro ou, sem ele, pelo `rish`); a receita no `CLAUDE.md` no lugar da porta 8746 e do `run-as`.
- [ ] **Passo 5:** rodar: passam. `VERSION`, push, nuvem verde; o Build APK confere no manifesto gerado que o receptor exige `DUMP`.

### Tarefa 7: as janelas dos servidores

**Arquivos:** Criar `MediaPlayer/IbhServerWindow.qml`, `MediaPlayer/AgentServerWindow.qml`, `MediaPlayer/AgentServerSettings.qml`; Modificar `src/presentation/style/drawwindows.{h,cpp}` (`DrawServerWindow`), `MediaPlayer/ScriptBridgeSettings.qml` (abre a janela), `MediaPlayer/LogWindow.qml` (os dois endereços no alto), `MediaPlayer/CMakeLists.txt`, `i18n/…`, `VERSION`; Teste: `tests/tst_ui_serverwindows.cpp`.

- [ ] **Passo 1:** `tst_ui_serverwindows`: ligar pela janela faz o servidor escutar e mostrar o endereço; o log da janela do IBH mostra um pedido feito a ele e não mostra um do servidor dos agentes; Revogar tira o cliente da lista e o token dele passa a dar 401; tocar no endereço na janela de log abre a janela daquele servidor. Rodar: falha.
- [ ] **Passo 2:** as duas janelas (opção, endereço, estado, token com copiar, os clientes com Revogar, a `LogView` com o `categoryFilter`), a aba "Agentes", a porta da janela do IBH no `ScriptBridgeSettings.qml`. Traduções.
- [ ] **Passo 3:** rodar: passa. `VERSION`, push, nuvem verde.

### Tarefa 8: o Image Board Helper

**Arquivos (OwlView):** Modificar `src/ts/bridge.mts` (`GET /` com a marca, `POST /v1/pair`, `POST /v1/log`), `src/ts/contract.d.ts`, `src/connection/bridge/*` (o código de uso único, o botão Abrir no Firefox com `#pair=`), `MediaPlayer/IbhServerWindow.qml`, `VERSION`; Testes: `npm test` do `src/ts`, `tests/tst_ibhpairing.cpp`.

**Arquivos (ImageBoardHelper):** Modificar `src/header.txt` (`@include http://127.0.0.1:*/`, versão), `src/core/site.ts` (`VERSION`), `src/post/app.ts` (o endereço guardado no GM no lugar do `APP_SERVER`, o pareamento, o envio do log), `src/main.ts` (na página da marca, só o painel), `src/panel/panel.ts` (o campo do endereço), `src/core/strings.ts` (as duas tabelas), `types/qtmediaplayer.d.ts`, `CHANGELOG.md`, os dois READMEs, `tools/smoke.js`.

- [ ] **Passo 1 (OwlView):** testes: `GET /` sem token devolve a página com `<meta name="owlview" content="ibh">` e nenhum dado; nenhuma outra rota aceita pedido sem token; o código vale uma vez e por 60 s; errado, vencido ou repetido dá 401; a sexta tentativa errada no minuto é recusada; o `POST /v1/pair` certo devolve só o token do IBH; o `POST /v1/log` grava as linhas na categoria `owl.ibh.script` e recusa mais de 50. Rodar: falham.
- [ ] **Passo 2 (OwlView):** as rotas, o código de uso único, o botão Abrir no Firefox; o contrato novo no `src/ts/contract.d.ts`. Rodar: passam.
- [ ] **Passo 3 (ImageBoardHelper):** testes: o pareamento (o `#pair=` vira token guardado no GM e some do endereço); sem a marca, nada acontece na página; o envio do log manda só as linhas novas, em lotes de 50, sem o token; o `smoke` abre a página (servida por um servidor de teste numa porta qualquer) e o painel monta sem erro; `npm run check` verde. Rodar: falham.
- [ ] **Passo 4 (ImageBoardHelper):** o código; o contrato igual byte a byte ao do app; versão, `CHANGELOG`, READMEs; `npm run build` e `npm run check`.
- [ ] **Passo 5:** um PR em cada repositório, mergeados juntos; `VERSION` do app, nuvem verde nos dois.

### Fechamento

- [ ] O que só o celular confere vai para o `TODO.md` ("Testar no celular"): as notificações e os botões, a aprovação, se o Termux lê `/data/local/tmp/owlview/`, o `dumpsys` pelo `rish`, o script no Firefox com a página em branco.
- [ ] O `done.md` ganha o resumo; o `docs/api/namespaces.dox` as classes novas; o `docs/file-index.md` regenerado.
- [ ] Revisão de toda a branch por um revisor novo antes do último merge.
