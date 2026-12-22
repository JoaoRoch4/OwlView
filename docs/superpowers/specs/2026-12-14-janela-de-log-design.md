# A janela de log (2026-12-14)

## Progresso

Aprovado pelo usuário em 2026-12-14 ("Pode ir, pode começar"). O plano passo a passo é `docs/superpowers/plans/2026-12-14-janela-de-log.md`; quem continuar marca aqui cada parte concluída, com o commit e a execução da nuvem que a provaram.

- [x] 1. O log para o Qt no owl-stl (`include/owl/external/qt/log/`, 0.8.0) — feito: owl-stl `8b7e6f6`, OwlView `436377f`
- [x] 2. O log do app (o `AppLog`, os macros fora) — feito: `c141ccf` (com o `1e751a1` e o `4f5685c`); a thread do log veio depois (owl 0.10.0, `85acb2c`)
- [x] 3. Os comandos (`AppCommands`) — feito: `6631a9e`; na `main` no `fbdeea5`, Tests 49256783076, X11 49256782866, Build APK 49256782890
- [ ] 4. A janela de log
- [ ] 5. Os dois servidores separados (portas dinâmicas, notificações) — em parte: o servidor de debug já existe nos três apps (release na 8748, `9e689b4`), com o `dumpsys` do `BridgeService`
- [ ] 6. Os agentes se conectarem sozinhos (`dumpsys`, `rish`, Shizuku, aprovação, `agent_server`)
- [ ] 7. As janelas dos servidores
- [ ] 8. O Image Board Helper (página em branco, pareamento, log do script) — em parte: o log do script (`POST /v1/log`, a categoria `owl.bridge.ibh.script`, a janela `BridgeLogWindow.qml` aberta pelo "Log do userscript" da aba do IBH, com o filtro de categoria do `LogModel` que inclui as de baixo), 0.1.40-beta; falta o lado do script

## Intenção

O usuário pediu (2026-12-14): "faça um janela de mostre o log do app seguindo a hierarquia", "Com uma caixa para digitar comandos", "Em todos com o log da stl que funciona em runtime mais portada pro qt em uma pasta separada", "no owl-stl em include/owl/external/qt/log".

Hoje o app grava o log de cada execução num arquivo (`src/core/logfile`) e, só nos apps depuráveis, guarda as últimas 500 linhas na memória para a ponte de debug (`src/core/debuglog`). Nada mostra esse log dentro do app: para ver o que ele está fazendo é preciso o adb e o `logcat`. A janela traz o log para dentro do app, ao vivo, e a caixa de comandos deixa mexer no próprio log (o nível, ligar e desligar) e no app (os comandos da ponte de debug), sem adb.

O log por baixo passa a ser o `owl::log` do owl-stl, que já muda de nível, liga e desliga e troca de destino com o programa rodando. Como ele não tem nada do Qt (o maestro também o usa), a ponte entre os dois fica numa pasta à parte do owl-stl, `include/owl/external/qt/log/`.

## Objetivos

- Uma janela de log nos três apps (o release, o `.debug` e o `.reldebug`), que segue a hierarquia das janelas: `DrawLogWindow` filha da `DrawDialog` no C++, `LogWindow.qml` filha do `AppDialog` no QML, como a janela de tags.
- As linhas da execução atual, ao vivo: a hora, a gravidade, a categoria e a mensagem.
- Uma caixa de comandos que muda o log de verdade enquanto o app roda (`level`, `log on|off`) e roda os comandos do app.
- Todo `qDebug`/`qInfo`/`qWarning`/`qCritical` e `console.*` do QML passa pelo `owl::log`, que decide o nível e para onde a linha vai.
- A ponte para o Qt reaproveitável por qualquer app Qt do usuário, no owl-stl.
- **Dois servidores** (o usuário, 2026-12-14: "separa o server de debug do ibh na janela propria com endereço e server proprio para os agentes acessarem", "Ai o app vai ter dois servers"): o do Image Board Helper e o dos agentes, cada um com o seu objeto, o seu endereço, o seu token e a sua janela.
- **A janela de cada servidor mostra o log dele** ("E log do ibh na janela dele no app").
- **Uma página em branco no servidor do IBH**, para abrir o script e configurá-lo sem entrar num site da internet ("+ um host em branco só para abrir o ibh e configurar sem ter que entrar em um site com internet").

## Não objetivos

- Declarar categorias de log (`Q_LOGGING_CATEGORY`) pelo resto do código do app. Hoje não há nenhuma; só os dois servidores ganham a sua (seção 7). A janela mostra a categoria quando houver, e agrupar por elas fica para depois.
- Ler na janela os logs das execuções anteriores. O botão de compartilhar entrega o arquivo da atual; os antigos continuam na pasta de sempre.
- Mandar o log para fora do celular.

## O que faria isto falhar mesmo funcionando

- Gravar em disco ou esperar o disco na thread da tela (os ANRs de 2026-10-18).
- A janela engasgar com milhares de linhas, ou o log ficar lento porque a janela está aberta.
- O `logcat` perder linhas: o adb continua sendo o caminho dos agentes.
- O log do app depender de macros (o `qDebug` e os irmãos, o `Q_LOGGING_CATEGORY`): o log é de templates, com o formato conferido na compilação e o nível mudável em tempo de execução, como o `owl::log` original.
- O maestro, que não tem Qt, passar a precisar do Qt por causa do owl-stl.

## Restrições

- **O owl-stl continua sem Qt no que ele mesmo compila.** A pasta `include/owl/external/qt/` é só de headers; o build do owl-stl nunca a compila nem procura o Qt, e o vcpkg a instala junto com o resto de `include/owl` (`install(DIRECTORY include/owl …)`). Quem a inclui já linka o Qt. Os testes dela ficam no OwlView, como os do `owl::serial` (`tst_owlserial`).
- Regras do OwlView: QML só para mostrar e repassar toques (o modelo, os filtros e os comandos ficam em C++); tudo tipado para o QML (`Q_GADGET`/`QML_VALUE_TYPE`, `Q_PROPERTY` `FINAL`); nenhum disco na thread da tela; `owl::core::Mutex` com `OWL_GUARDED_BY` em dado partilhado; sem `std::function` nas tabelas (ponteiros de função, lambdas sem captura, `owl::HDelegate`); `qsTr` em todo texto, traduzido no `.ts`; estilo Material; a versão sobe no commit que muda o app.
- Regras do owl-stl: sem macros, sem estado global no `owl::log` (o app é dono do `Logger`), sem heap no caminho de uma linha do `owl::log`.

## Abordagens

- **A. O log do Qt no owl-stl, em `include/owl/external/qt/log/`, só headers.** Escolhida pelo usuário ("no owl-stl em include/owl/external/qt/log"), e depois refeita na forma do original ("com templates e nível dinâmico em tempo de execução, sem macros"): um `Logger` irmão do `owl::log` para o Qt, e não só uma ponte para os macros do Qt. Fica ao lado do `owl::log` e qualquer app Qt a reaproveita; o vcpkg não precisa do Qt para instalar o owl. Custa uma versão nova do owl-stl e a troca do port no OwlView.
- **B. A ponte no OwlView, em `src/core/log/`.** Mais simples (o owl-stl não muda), mas só o OwlView a usaria.
- **C. Uma biblioteca compilada `libowl-qt.a` no owl-stl.** Descartada: o vcpkg teria de achar o Qt do Android para compilá-la, e o Qt do app vem de fora do vcpkg.

## O desenho

### 1. O `owl::log` (owl-stl, `include/owl/log/`)

O original continua como está para o maestro. Uma mudança, para o irmão do Qt reaproveitá-lo sem copiar: o `Format<Args...>` (o formato conferido na compilação com o `source_location`) sai do `logger.h` para um header próprio (`include/owl/log/format.h`), que o `logger.h` inclui; nada muda para quem usa. O `Level`, o `Build` e o `default_level` já estão no `level.h`.

A versão do owl-stl sobe para 0.8.0. O `src/log/headers.cpp` confere que o `logger.h` continua compilando como antes.

### 2. O `owl::log` para o Qt (owl-stl, `include/owl/external/qt/log/`, namespace `owl::external::qt::log`)

O usuário (2026-12-14): "o log tem que ser igual o original, com templates e nível dinâmico em tempo de execução, sem macros", refeito "não exatamente do zero, mas para funcionar numa janela do QML". O app deixa de logar pelos macros do Qt (`qDebug`, `qInfo`, `qWarning`, `qCritical`, `qFatal`, que são macros) e passa a logar pela mesma forma do `owl::log`; a ponte do message handler fica só para o que o app não escreve (as mensagens do próprio Qt e o `console.*` do QML).

Só headers, cada um com uma responsabilidade:

- **`logger.h`:** o `Logger` do Qt, irmão do `owl::log::Logger` e com a mesma forma: o `Build` no construtor, `set_enabled`/`set_level` atômicos que valem na hora, `trace`/`debug`/`info`/`warning`/`error` como templates com o `owl::log::Format<Args...>` (o formato conferido quando o app compila, como o `std::format`, e o `std::source_location` da chamada), sem macro e sem estado global. O que muda: a mensagem vira `QString` (formatada no buffer da pilha, como o original, e convertida uma vez), e o registro (`Record` do Qt) leva a hora, o nível, a categoria, a mensagem e o lugar da chamada para os destinos. Ele reaproveita do original o `Level`, o `Build`, o `default_level` e o `Format`, sem copiá-los.
- **`category.h`:** a categoria como objeto, não como macro (no lugar do `Q_LOGGING_CATEGORY`): um nome (`"owl.bridge.ibh"`) e um nível próprio, também atômico e mudável em tempo de execução (por padrão, o do `Logger`). `constinit`, declarada onde o código a usa.
- **`format.h`:** os `std::formatter` dos tipos do Qt que o app passa ao log (`QString`, `QStringView`, `QByteArray`, `QUrl`, `QLatin1StringView`), para `info(kFiles, "abriu {}", url)` compilar e ser conferido.
- **`level.h`:** `owl::log::Level levelOf(QtMsgType)` (`QtDebugMsg` → `kDebug`, `QtInfoMsg` → `kInfo`, `QtWarningMsg` → `kWarning`, `QtCriticalMsg` e `QtFatalMsg` → `kError`) e o nome da gravidade como o arquivo de log a escreve hoje (`DEBUG`, `INFO`, `WARN`, `ERROR`).
- **`bridge.h`:** a classe `QtBridge`, que instala um message handler do Qt e entrega cada mensagem do Qt e do QML, já formatada, ao `Logger` do Qt (por uma entrada que recebe a mensagem pronta, sem formatar de novo), com a categoria do Qt (menos a `default`). O handler de antes (o do `logcat` no Android) continua recebendo **toda** linha, em qualquer nível. O Qt só aceita um ponteiro de função como handler, então a ponte guarda o `QtBridge` instalado num ponteiro estático: é o único estado global, imposto pela API do Qt, e o comentário diz isso. `install()` uma vez; o destrutor devolve o handler de antes.
- **`ring.h`:** a classe `Ring`: as últimas N linhas, numeradas a partir de 1 (`seq`), com a hora, o nível, a categoria e a mensagem como `QString`; `since(seq)` (as linhas depois de `seq`, das mais velhas para as mais novas) e `last()`. Vale entre threads (uma trava). Ela é um destino do `owl::log` e avisa quem quiser saber de uma linha nova por um `owl::HDelegate` (sem `QObject`: um header sem moc não pode ter `Q_OBJECT`).
- **Um destino para vários** (o nome fica com o construtor): o `Logger` tem um destino só; este o reparte entre vários (`owl::HTalk`, ou um array de `owl::HDelegate`), na ordem.

Tudo isso também compila no maestro? Não precisa: o maestro nunca inclui `external/qt`.

Dois cuidados da ponte:

- **Uma linha escrita de dentro de um destino.** O `Logger` segura a trava enquanto chama o destino; se um destino der um `qWarning` (o arquivo que não abre), o handler o devolveria ao `Logger` e a thread travaria na própria trava. A ponte marca, por thread (`thread_local`), que está dentro de um destino, e uma mensagem que chega nesse meio-tempo vai só para o handler de antes (o `logcat`), sem passar pelo `Logger`. O teste cobre isso.
- **A mensagem fatal.** Depois de um `QtFatalMsg` o Qt encerra o app. A ponte a entrega como `kError` e, antes de voltar, chama um aviso de "vai morrer" que o app preenche (no OwlView, o `logfile::flush()`), para a linha chegar ao arquivo.

### 3. O log do app (OwlView)

- **Os macros saem do código do app:** as 71 chamadas de `qDebug`, `qInfo`, `qWarning`, `qCritical` e `qFatal` em 18 arquivos de `src/` passam para o log do app, com a categoria de cada pasta (`owl.library`, `owl.media`, `owl.bridge.ibh`…, as constantes num header só, `src/core/log/categories.h`). A forma da chamada é a do original: `owl::core::log::info(kLibrary, "{} arquivos em {}", count, folder)`, templates que levam ao `Logger` do `AppLog`. O `qFatal` vira um `error` seguido do que o app já fazia depois dele. Uma checagem no configure (ou um teste) recusa um `qDebug`/`qInfo`/`qWarning`/`qCritical`/`qFatal` novo em `src/`, e a regra entra no `CLAUDE.md`.
- **O QML** não tem nenhum `console.*` hoje; se tiver um dia, ele chega pela ponte.
- **`AppLog`** (`src/core/log/`, namespace `owl::core::log`, criado no `main.cpp` antes do `QGuiApplication`, como o `debuglog::install()` é hoje): é dono do `owl::log::Logger(owl::log::kBuild)`, do `QtBridge`, do `Ring` (2000 linhas) e do destino que reparte. Os destinos, na ordem: o arquivo da execução e o `Ring`.
- **O arquivo (`logfile`)** passa a ser um destino do `owl::log`: recebe o `Record` e escreve a mesma linha de hoje (`10:05:07.042 [WARN] categoria: mensagem`), ainda pela thread própria dele. O formato do arquivo não muda.
- **O `debuglog` sai.** A rota `/debug/log` da ponte de debug lê o `Ring` do `AppLog`, com a mesma resposta de hoje (`seq`, `time`, `text`), e o `Ring` existe nos três apps.
- **O nível** sai de `Preferences::logLevel` (salvo, `debug`, `info`, `warning` ou `error`; começa em `default_level(kBuild)`: `debug` no `.debug`, `info` no release e no `.reldebug`). O `AppLog` o aplica ao `Logger` quando abre e toda vez que ele muda. O `log off` desliga o `Logger` até o `log on` ou o fim da execução (não é salvo).

### 4. Os comandos (OwlView)

- **`AppCommands`** (`src/core/commands/` ou onde o construtor achar melhor): a tabela de comandos do app. Os sete da ponte de debug (`home`, `drawer`, `showTab`, `scrollTo`, `play`, `redoThumbs`, `setPreference`) saem do `kCommands` de `debugbridge.cpp` para ela, nos três apps; a `DebugBridge::command()` passa a chamá-la, e a resposta dela não muda (o `tst_ui_debugbridge` continua passando).
- **Os do log:** `help` (lista os comandos), `clear` (limpa a janela, não o arquivo), `level <debug|info|warning|error>` (muda `Preferences::logLevel`), `log on|off`, `filter <texto>` (o filtro de texto da janela).
- **A linha digitada:** `nome chave=valor chave2="dois termos"` vira o nome e os argumentos que o comando espera (os mesmos campos que a ponte recebe em JSON). Um nome desconhecido responde "comando desconhecido" e lista os parecidos.
- **No log:** cada comando entra como uma linha (`> showTab tab=files`), e a resposta logo depois (ok, ou o erro).

### 5. A janela (OwlView)

- **`DrawLogWindow`**, filha da `DrawDialog` (`src/presentation/style/drawwindows.h`): o vidro, a luz e a sombra de um diálogo, cantos de 16, como a `DrawTagWindow`. Mais larga que a de tags, porque as linhas são longas: as medidas ficam com o construtor, dentro do que a tela do celular dá em pé e deitado.
- **`LogWindow.qml`**, filha do `AppDialog`, com `draw: DrawLogWindow {}`. De cima para baixo:
  - o título "Log" e quantas linhas mostra;
  - os chips de gravidade (Debug, Info, Warning, Error): escolhem a menor gravidade **mostrada** (só a janela; o que o log grava é o `level`), como os chips da janela de tags;
  - o filtro de texto;
  - a lista das linhas (`ListView`, fonte monoespaçada, a linha quebra), com a etiqueta colorida da gravidade (Debug cinza `#9E9E9E`, Info na cor do texto, Warning âmbar, Error vermelho: as cores do app, nenhum preto puro). Ela rola sozinha enquanto está no fim e para quando o usuário sobe; um botão "↓" volta ao fim;
  - a caixa de comandos: Enter roda; a seta para cima e para baixo percorre os comandos digitados nesta execução; uma lista de sugestões completa o nome do comando;
  - Copiar (as linhas mostradas, para a área de transferência) e Compartilhar (o arquivo da execução, pelo compartilhar do Android).
- **`LogModel`** (C++, `QML_ELEMENT`): um `QAbstractListModel` sobre o `Ring`, com os papéis tipados; o filtro de gravidade e o de texto; o `following` (se está no fim); `run(QString)` que passa a linha à `AppCommands`; `copyShown()`. As linhas novas chegam pelo aviso do `Ring`, levadas à thread da tela por uma chamada em fila (`QMetaObject::invokeMethod` com `Qt::QueuedConnection`), em lotes, para muitas linhas seguidas não travarem a lista.
- **Onde abre:** uma aba nova "Log" nas Configurações (`SettingsPanel.qml`, `SettingsTabs`), com uma linha "Abrir o log" e a escolha do nível (`Preferences::logLevel`).
- **Os textos** em inglês no código (`qsTr`), traduzidos no `i18n/qtmediaplayer_pt_BR.ts`.

### 6. Os dois servidores (OwlView)

Hoje um `BridgeServer` só tem os dois ouvintes (o do script na 8745 e, nos apps depuráveis, o de debug na 8746/8747), um `QJSEngine` só e um protocolo só (`src/ts/bridge.mts`, que separa as rotas pelo `routeOn()`); o de debug só liga pelo `--debug-bridge` com o token do arquivo. Eles se separam:

- **O servidor do IBH** (`BridgeServer`/`ScriptBridge`, como hoje): só o contrato do script (`/v1/*`), em `127.0.0.1` numa porta dinâmica (abaixo), nos três apps, ligado pela opção dele (`Preferences::scriptBridge`), com o token dele (`Preferences::bridgeToken`). Saem dele o `debugOverride`, o `routeOn()` e a superfície `debug` do `bridge.mts`. O contrato (`src/ts/contract.d.ts`) não muda.
- **O servidor dos agentes** (novo, `AgentServer`, em `src/connection/agent/`): um `QTcpServer` e um `QJSEngine` próprios, com as rotas de hoje do `src/ts/debug.mts` (`/debug/state`, `log`, `tree`, `tap`, `hold`, `drag`, `command`), as mesmas respostas, para o `curl` dos agentes e o `owlview-docs` não mudarem. O que o `bridge.mts` e o `debug.mts` dividem (ler o HTTP, conferir o token sem vazar o tempo, montar a resposta) vai para um módulo comum do `src/ts` (o nome fica com o construtor), e o `dist/` é gerado e commitado como hoje.
  - **Nos três apps**, desligado por padrão. Uma opção própria (`Preferences::agentServer`, salva) e um token próprio (`Preferences::agentToken`, 16+ caracteres, gerado quando a opção liga pela primeira vez e trocado por um botão). O `--debug-bridge` com o token do arquivo `files/debug-bridge.token` continua ligando-o na abertura (o caminho do adb e do maestro), sem mudar a opção salva.
  - Sempre `127.0.0.1` numa porta dinâmica (abaixo), nunca cabeçalhos CORS, como o do IBH.
  - **Os comandos** que ele recebe (`/debug/command`) são os da `AppCommands`, os mesmos da caixa da janela de log.
- **Portas dinâmicas** (o usuário, 2026-12-14: "deixa as portas dinâmicas logo… o app verifica alguma porta disponível para cada servidor e salva aquela porta. E quando ele ligar de novo, ele verifica se a porta ainda está disponível. Se não tiver, ele gera outra"): cada servidor guarda a sua porta nas Configurações (`Preferences::bridgePort` e `Preferences::agentPort`). Ao ligar, ele tenta escutar na porta salva; se não houver uma salva, ou ela estiver ocupada, escuta na porta 0 (o sistema escolhe uma livre), salva a que recebeu e a usa daí em diante. As portas fixas saem do `addresses.h` (`OWL_BRIDGE_PORT`, `OWL_DEBUG_BRIDGE_PORT`, `OWL_RELDEBUG_BRIDGE_PORT` e o `OWL_BRIDGE_ADDRESS`); fica o `OWL_BRIDGE_HOST`. Os dois servidores nunca ficam na mesma porta (cada um escuta antes de salvar).
- **Os agentes acham o app sozinhos** (o usuário, 2026-12-14: "deixa a porta visível para os agentes já se comunicarem sozinhos, sem que eu tenha que ficar copiando o endereço para eles"):
  - **Pelo adb, nos três apps:** o `AgentService` (que roda enquanto o servidor dos agentes escuta) responde ao `dumpsys`: `adb shell dumpsys activity service <pacote>/com.rocha.owlview.AgentService` imprime o endereço e o token do servidor dos agentes (`agent 127.0.0.1:41873 token=…`), e o `BridgeService` só o endereço do IBH (`ibh 127.0.0.1:39211`). O Android só deixa o `dumpsys` a quem tem a permissão `DUMP` (o shell do adb, nenhum app comum), e quem tem o adb já manda no celular inteiro, então o token ali não abre nada novo. Nada impresso quer dizer que nenhum servidor está ligado. O token do IBH nunca sai por ali.
  - **Pelo `rish` também:** o `rish` (o terminal do Shizuku) roda como o mesmo shell do adb, então o mesmo `dumpsys` funciona por ele, sem o adb (o usuário, 2026-12-14: "pelo [rish] ele já acha … você não precisa nem digitar o token").
  - **Ligar sem tocar na tela:** um aviso do Android (broadcast `com.rocha.owlview.action.AGENT_SERVER` com `on`/`off`) que o app só aceita de quem tem a permissão `DUMP` (o receptor a exige), ou seja, do shell pelo adb ou pelo `rish`. Nenhum outro app o liga.
  - **A porta num arquivo, pelo Shizuku do app** (o usuário escolheu "a A, mas já com a funcionalidade da B"): com a permissão do Shizuku que o app já pede (`AppAccess.kt`, hoje sem uso), o app grava, como o shell, a porta de cada servidor ligado em `/data/local/tmp/owlview/<pacote>.json` (`{"agent": 41873, "ibh": 39211}`, legível por todos; apagado quando o servidor desliga). **Nunca o token:** tudo o que o shell grava ali qualquer app lê. Os agentes leem a porta sem adb nem `rish`; o token continua vindo pelo `dumpsys`. A conferir no celular: se o Termux lê `/data/local/tmp` (o SELinux pode negar); se não, a porta vai para a pasta de mídia do app (`/sdcard/Android/media/<pacote>/`), que o app grava sem o Shizuku. Sem o Shizuku rodando, o arquivo só não existe.
  - **Uma ferramenta no `owlview-build`** (`buildmcp/`): `agent_server(package)` lê a porta do arquivo, liga o servidor pelo aviso se ele estiver desligado e pega o token pelo `dumpsys`, pelo adb do maestro ou, sem ele, pelo `rish`, e devolve o endereço e o token prontos, e o `CLAUDE.md` troca a receita da ponte de debug (o token escrito com `run-as`, a porta 8746) por ela. Num app depurável o agente ainda pode escrever o token dele em `files/debug-bridge.token` e abrir com `--debug-bridge`, como hoje.
  - **Também à vista:** a janela do servidor e a notificação mostram o endereço, e o servidor escreve uma linha no log ao escutar (`agent server on 127.0.0.1:<porta>`), que chega ao `logcat`.
- **Aprovar ou bloquear pela notificação** (o usuário, 2026-12-14: "qualquer coisa, o app só dá uma notificação assim, tal, está tentando se conectar com o app, aprovar ou bloquear", no lugar de uma senha fixa no código, que nos repositórios públicos e no APK ficaria à vista de todos):
  - Os dois servidores aceitam um pedido de conexão sem token: `POST /v1/connect {name}` no do IBH e `POST /debug/connect {name}` no dos agentes, que respondem `202 {request}`. O app mostra uma notificação: "‹nome› quer se conectar ao OwlView (servidor dos agentes)", com **Aprovar** e **Bloquear**.
  - Quem pediu pergunta a cada segundo (`GET …/connect/<request>`): `pending`, `blocked`, ou, depois do Aprovar, o token daquele cliente (`{token}`), uma vez só.
  - Cada cliente aprovado ganha o token dele, salvo com o nome e a data; a janela do servidor lista os clientes e tem "Revogar" em cada um. O token do servidor (o do `dumpsys` e do pareamento) continua valendo.
  - O nome é o que o cliente diz, e qualquer um pode dizer qualquer nome; a guarda é você aprovar só o que acabou de começar. A notificação diz isso numa linha ("Aprove só se foi você que pediu agora").
  - Limites: um pedido pendente por vez em cada servidor, que vence em 2 minutos sem resposta; Bloquear recusa aquele nome por 10 minutos; mais de 5 pedidos por minuto são recusados sem notificação. Os pedidos e as respostas entram no log do servidor.
  - Os caminhos sem notificação continuam: os agentes pelo `dumpsys` (adb ou `rish`) e o script pelo código de uso único do botão "Abrir no Firefox". A notificação é para o resto (um agente sem adb nem `rish`, o script em outro navegador).
- **Uma notificação para cada servidor** (o usuário, 2026-12-14: "o servidor de debug, ele ganha a própria notificação também. Então dá para controlar as duas, porque elas vão ser diferentes"): dois serviços em primeiro plano, cada um com o seu canal e a sua notificação, e cada um roda enquanto o seu servidor escuta.
  - **O do IBH** (o `BridgeService` de hoje): o endereço do servidor e os botões **Abrir no Firefox**, **Desligar servidor** e **Fechar app**.
  - **O dos agentes** (um serviço novo, `AgentService`): o endereço, quantos clientes estão conectados e os botões **Abrir o log** (abre o app na janela do servidor dos agentes), **Desligar servidor** e **Fechar app**.
  - **Desligar servidor** (o usuário: "eu não quero fechar o app, mas eu também não quero mais servidor ligado") desliga só o servidor daquela notificação, como a opção dele nas Configurações (desligado fica salvo, e na próxima abertura ele continua desligado); o serviço dele para e a notificação some, e o app e o outro servidor continuam. O Android mostra até três botões numa notificação, por isso são três em cada.
  - Os pedidos de conexão (Aprovar ou Bloquear) saem como notificações à parte, no canal do servidor que recebeu o pedido.


### 7. A janela de cada servidor (OwlView)

- **Uma janela por servidor**, filhas da `DrawDialog`/`AppDialog` como a de log: a do IBH e a dos agentes. No alto, a opção de ligar, o endereço, o estado (escutando, ou o erro, como `BridgeServer::error`) e o token com um botão de copiar; embaixo, o log daquele servidor.
- **O log de cada servidor** é a mesma lista da janela de log, só com as linhas da categoria dele: o código dos servidores passa a escrever com uma categoria própria (`owl.bridge.ibh` e `owl.bridge.agent`, `Q_LOGGING_CATEGORY`), e cada pedido vira uma linha (o método, a rota, o resultado e se o token passou; nunca o token nem o corpo). A lista da janela de log vira um componente (`LogView.qml`) usado pelas três janelas, e o `LogModel` ganha um filtro de categoria.
- **Onde abrem:** a do IBH pela aba do servidor nas Configurações, que hoje é o `ScriptBridgeSettings.qml` (ele vira a porta da janela); a dos agentes por uma aba nova "Agentes" nas Configurações. A janela de log mostra no alto os dois endereços com o estado de cada um; um toque abre a janela daquele servidor.

### 8. O Image Board Helper (OwlView e `JoaoRoch4/ImageBoardHelper`)

O usuário autorizou mudar o TypeScript do script ("Você pode modificar o TypeScript do ibh"). As mudanças do contrato (`types/qtmediaplayer.d.ts` do script, copiado byte a byte em `src/ts/contract.d.ts` do app) vão nos dois repositórios juntos.

- **A página em branco:** o servidor do IBH responde `GET /` (e só ele) com uma página HTML estática, sem token, sem nenhum dado do app e sem script: o título "OwlView" e uma linha dizendo que ali o Image Board Helper abre o painel. Ela leva uma marca (`<meta name="owlview" content="ibh">`), porque o `@include` do script pega qualquer servidor do próprio celular: sem a marca, o script não faz nada na página. É a única rota sem token, e ela não lê nem muda nada. A janela do IBH ganha um botão "Abrir no Firefox", que abre a página no endereço atual (o mesmo Firefox da notificação).
- **O script se configura sozinho, sem digitar o token:** o botão "Abrir no Firefox" abre a página com um código de uso único no fim do endereço (`/#pair=<código>`, válido por 60 segundos e uma vez só). Na página, o script troca o código pelo token numa rota nova do contrato (`POST /v1/pair {code}` → `{token}`), guarda o token e a porta no armazenamento GM e apaga o código do endereço (`history.replaceState`). O histórico do Firefox fica só com um código já usado e vencido. Um código errado, vencido ou repetido dá 401, e o servidor recusa mais de 5 tentativas erradas por minuto. Digitar o token no painel continua possível.
- **O script nessa página:** um `@include` para `http://127.0.0.1:*/` no `src/header.txt` (qualquer porta, porque ela é dinâmica) e, nessa página, só o painel (sem feed, sem miniaturas, sem perfil de site), para configurar o script e o token do app. Mudar o cabeçalho faz o Violentmonkey pedir confirmação ao atualizar.
- **A porta do app no script:** o `APP_SERVER` fixo (`http://127.0.0.1:8745`, `src/post/app.ts`) sai. O script guarda o endereço do app no armazenamento GM (como o token): quando ele roda na página em branco, a porta é a da própria página, e ele a guarda sozinho; o painel também tem o campo, para mudá-la à mão. Se a porta mudar (o app gerou outra), abrir a página de novo pelo botão do app a corrige. Sem endereço guardado, o ⬇ App e o ⚡ 1080p vão pelo intent, como hoje quando o servidor não responde.
- **O log do script no app:** com o `appBridge` ligado e o app respondendo, o script manda as linhas novas do log dele (as mesmas do "Copiar log", que já são escritas para colar em issues) por uma rota nova do contrato, `POST /v1/log` (`{lines: [{time, level, text}]}`, até 50 por pedido, só as que ainda não mandou, com o token). O app as escreve no log dele na categoria `owl.bridge.ibh.script` (sob a `owl.bridge` do servidor, para o filtro dela pegar as duas), e a janela do IBH as mostra junto com os pedidos do servidor. O script nunca manda o token, o cookie nem a chave da API (o log já não os tem; o teste confere).
- O servidor do IBH precisa estar ligado para a página abrir; desligado, o Firefox mostra que não conectou.

### 9. Testes

- **owl-stl:** `src/log/headers.cpp` com o `format.h` separado (o `logger.h` compila como antes).
- **OwlView, o log do Qt (`tst_owlqtlog`, as partes sem a ponte):** um `info(kCat, "{} de {}", QString, QUrl)` chega ao destino com a mensagem, o nível, a categoria e o lugar da chamada; um formato errado não compila (conferido por um `requires` no teste); `set_level` e o nível da categoria valem na hora, inclusive entre threads; desligado, nada chega.
- **OwlView, a ponte (`tst_owlqtlog`):** um `qWarning` com categoria chega ao `Logger` com o nível e a categoria certos; abaixo do nível não chega ao destino, mas chega ao handler de antes; o `Ring` guarda as últimas N, numera em ordem e responde `since()`/`last()`; o destrutor devolve o handler de antes; um destino que dá um `qWarning` não trava e a linha dele chega ao handler de antes; uma fatal chama o aviso antes de voltar (num handler de teste que não aborta).
- **OwlView, o modelo (`tst_logmodel`):** os filtros de gravidade e de texto; o `following`; um lote de mil linhas chega inteiro e em ordem.
- **OwlView, os comandos (`tst_appcommands`):** a linha digitada vira nome e argumentos (aspas, `=` no valor, sem argumentos); nome desconhecido; `level`, `log off`/`log on`, `clear`, `filter`; os sete comandos movidos respondem como antes (o `tst_ui_debugbridge` também).
- **OwlView, a tela (`tst_ui_logwindow`):** abre pelas Configurações; tocar no chip Warning esconde as linhas Info; digitar `level warning` e Enter faz um `qInfo` seguinte não aparecer na janela nem no arquivo; a seta para cima traz o último comando; Copiar põe as linhas mostradas na área de transferência.
- Os testes rodam na nuvem (Tests), como o resto.

- **OwlView, os servidores (`tst_agentserver` e os testes do `bridge.mts`/`debug.mts` no `npm test`):** o servidor dos agentes responde `/debug/state` com o token dele e recusa o do IBH; o do IBH responde 404 a `/debug/*` e recusa o token dos agentes; desligar um não derruba o outro; `GET /` do IBH devolve a página sem token e nenhuma outra rota aceita pedido sem token; cada pedido vira uma linha na categoria do servidor, sem o token.
- **OwlView, as janelas dos servidores (`tst_ui_serverwindows`):** ligar pela janela faz o servidor escutar e mostrar o endereço; o log da janela do IBH mostra um pedido feito a ele e não mostra um do servidor dos agentes.
- **OwlView, o pareamento:** o código vale uma vez e por 60 segundos; errado, vencido ou repetido dá 401; a sexta tentativa errada no minuto é recusada; o `POST /v1/pair` certo devolve o token do IBH e nenhum outro dado.
- **OwlView, a aprovação:** um pedido sem token fica pendente até Aprovar (devolve o token do cliente uma vez) ou Bloquear; vence em 2 minutos; um segundo pedido com um pendente é recusado; Bloquear recusa o nome por 10 minutos; o sexto pedido no minuto é recusado; um token revogado dá 401. A notificação em si é conferida no celular (`TODO.md`).
- **OwlView, o botão Desligar servidor:** a ação de cada notificação desliga só a opção do servidor dela, ele para de escutar e o outro continua, com o app aberto (pelo mesmo caminho que o Kotlin chama, testado do lado do C++).
- **OwlView, o aviso de ligar:** o receptor exige a permissão `DUMP` (conferido no manifesto gerado, no Build APK).
- **ImageBoardHelper:** o pareamento pela página (o código vira token guardado e some do endereço); o `smoke` abre a página em branco (servida por um servidor de teste numa porta qualquer), o painel monta sem erro e o endereço é guardado; o envio do log manda só as linhas novas, em lotes de 50, sem o token; o `tsc` confere o contrato novo.
- **OwlView, a descoberta:** o texto do `dumpsys` (montado em C++ e testado ali: os dois ligados, só um, nenhum; o token do IBH nunca aparece) e a ferramenta `agent_server` do `buildmcp`, com um adb falso, nos testes dele.
- **OwlView, as portas:** com a porta salva livre, o servidor volta nela; ocupada (um `QTcpServer` de teste nela), escuta em outra e salva a nova; os dois servidores nunca ficam na mesma.

### 10. A ordem

1. owl-stl: o `format.h` separado e `include/owl/external/qt/log/` (o `Logger` do Qt, a categoria, os formatters, a ponte e o `Ring`), 0.8.0, com um PR próprio.
2. OwlView: o port `owl` no commit novo (REF, SHA512, versão), o `AppLog`, o `logfile` como destino, o `debuglog` fora, a `/debug/log` no `Ring`, as 71 chamadas dos macros trocadas pelo log do app e a checagem que recusa um macro novo.
3. OwlView: a `AppCommands` com os comandos movidos e os do log.
4. OwlView: o `LogModel`, a `DrawLogWindow`, a `LogWindow.qml` e a aba das Configurações.
5. OwlView: o `AgentServer` separado do `BridgeServer`, com o protocolo dividido no `src/ts`, as portas dinâmicas, as categorias de log dos dois e as duas notificações (o `AgentService` novo e o Desligar servidor em cada uma).
6. OwlView: os caminhos dos agentes e a aprovação: o `dumpsys` dos dois serviços, o aviso de ligar (só o shell), o arquivo da porta pelo Shizuku do app, os pedidos de conexão com Aprovar e Bloquear e os tokens por cliente; no `buildmcp`, a ferramenta `agent_server`; no `CLAUDE.md`, a receita nova no lugar da ponte de debug.
7. OwlView: o `LogView.qml`, as janelas dos dois servidores (com os clientes aprovados e o Revogar) e as abas.
8. OwlView e ImageBoardHelper: a página em branco com a marca, o pareamento pelo código de uso único, o endereço guardado no script, o `POST /v1/log` e o contrato novo, um PR em cada repositório, mergeados juntos.

Cada passo do OwlView sobe a versão e passa nos Tests, no X11 e no Build APK da nuvem antes do seguinte.

## Deixado ao construtor

- As medidas da janela (largura, altura, o tamanho da fonte das linhas) dentro do celular em pé e deitado.
- Onde exatamente ficam a `AppCommands` e o `LogModel` no `src/` (a regra das pastas por papel do `src/CLAUDE.md`).
- O nome e a forma do destino que reparte (`HTalk` ou um array de `HDelegate`).
- O tamanho dos lotes do `LogModel`.

## Decisões minhas (para o usuário conferir)

1. O `logcat` continua recebendo toda linha, em qualquer nível: o `level` vale para o arquivo, a janela e a ponte de debug, não para o adb.
2. Os sete comandos da ponte de debug valem nos três apps, inclusive o `setPreference` e o `redoThumbs`, porque é o próprio usuário que os digita.
3. O nível fica salvo nas Configurações (`Preferences::logLevel`); o `log off` não fica.
4. Os chips da janela filtram só o que ela mostra; o `level` filtra o que o log grava.
5. A janela abre por uma aba nova "Log" nas Configurações.
6. O `Ring` guarda 2000 linhas.
7. O servidor dos agentes existe nos três apps, desligado por padrão, como os comandos (o usuário pediu a janela e os comandos "em todos"). No release ele passa a poder tocar e arrastar na tela e ler a árvore dela; a guarda é a mesma do IBH (só `127.0.0.1`, o token de 16+ caracteres) e ele só liga pela opção ou pelo `--debug-bridge` com o arquivo.
8. Os agentes acham o endereço e o token do servidor dos agentes pelo `dumpsys` do `AgentService` (só o adb o lê), nos três apps, e pela ferramenta `agent_server` do `owlview-build`. Uma consequência: um relatório de bug do Android (`adb bugreport`) traz o `dumpsys` dos serviços, então levaria esse token; ele só vale para `127.0.0.1` do próprio celular.
9. As rotas dos agentes continuam em `/debug/*`, para os agentes e o `owlview-docs` não mudarem.
10. A página em branco fica na raiz (`/`) do servidor do IBH, sem token e sem dados, e é por ela que o script aprende a porta do app.
11. O script manda ao app as linhas do log dele em lotes de até 50, só com o `appBridge` ligado.
12. O servidor dos agentes continua com token, mas ninguém o digita: os agentes o pegam pelo `dumpsys` (adb ou `rish`), e o script do IBH pelo código de uso único da página. Sem token, qualquer app do celular poderia mandar no OwlView com o servidor ligado.
13. O arquivo da porta nunca leva o token, porque o que o shell grava ali todo app lê.
14. Nenhuma senha fixa no código: os repositórios são públicos e qualquer app lê o APK. No lugar dela, a notificação de aprovar ou bloquear, com um token por cliente aprovado, revogável na janela do servidor.
15. **Exportar e o logcat** (o usuário, 2026-12-22: "Faz um botão que exporta o log do AllView para um arquivo e também faz o log capturar, se possível, o logcat do Android"). O botão Exportar grava `Download/OwlView-log-<data>.txt`: o arquivo inteiro da execução e, no fim, o que o Android guardou do app (`logcat -d`). Enquanto o log está ligado, uma thread segue o `logcat` do app e junta as linhas ao log, na categoria `owl.android.logcat` (Configurações → Log, "Capturar o log do Android"). O Android só mostra a um app as linhas dele mesmo. As linhas que o próprio log escreveu lá ficam de fora, senão voltariam para sempre.
16. **Rápida** (o usuário: "aquela janela é super lenta"): fechada, a janela não lê nenhuma linha (`LogModel::active`); aberta, o texto é desenhado por glifos prontos e o vidro não se refaz a cada quadro (`docs/design.md`).
