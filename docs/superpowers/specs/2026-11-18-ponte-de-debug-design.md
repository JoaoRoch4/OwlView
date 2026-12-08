# Ponte de debug: ler e controlar o app de debug pela porta do servidor — design

2026-11-18. Conversa com o usuário nesta data ("você poderia usar a porta do app e token para fazer debug, ler calls e controle"; "ambos"; caminho "1").

## A intenção

Hoje o Claude depura o app no celular de fora: `adb shell input` para tocar (cego, por coordenada), `uiautomator dump` para achar os botões (só com `--a11y`), e o `logcat` para ler o estado (as linhas `thumbs:`, `scrub:`). Nesta data isso custou caro: a fila de miniaturas, a chave do scrub e a memória das listas foram investigadas lendo o logcat e adivinhando onde tocar.

O app já tem um servidor HTTP só em `127.0.0.1:8745`, com token (o `ScriptBridge`, para o Image Board Helper). A ideia: **o app de debug** usa esse mesmo servidor para responder a rotas de debug — ler o estado e controlar o app, tanto por comandos do próprio app quanto por toques na tela.

## Objetivos

1. **Ler:** o estado das miniaturas (a mesma informação da linha `thumbs: N waiting…`), a memória do processo, o que está na tela (Home e aba, gaveta aberta, o que toca e onde), as últimas linhas do log do app, e a **árvore de itens visíveis** (tipo, `objectName`, nome acessível, texto, retângulo na tela).
2. **Comandos do app:** abrir uma gaveta ou aba, rolar uma lista até um item, tocar um arquivo, refazer as miniaturas, mudar uma preferência.
3. **Toques:** tocar, segurar e arrastar em coordenadas da cena (as que a árvore informa), entregues por dentro da janela do Qt Quick.
4. Tudo pelo `curl` do container, sem o adb tocar na tela.

## Não-objetivos

- **Nada disso no app de release.** As rotas não existem lá (404), nem o comportamento: o release compila só um tipo vazio com os sinais de navegação, que nunca disparam (decisão do Claude: o `Main.qml` é fortemente tipado e precisa do tipo para as `Connections`; a alternativa, um QML só de debug num `Loader`, complicaria o qmllint e os testes de tela).
- **Não muda o contrato com o Image Board Helper** (`types/qtmediaplayer.d.ts`, cópia em `src/ts/contract.d.ts`): as rotas de debug ficam fora dele, num prefixo próprio.
- **Nenhuma captura de tela.** A regra do projeto ("nunca capture a tela do celular… enquanto o usuário pode estar nele") vale; a árvore de itens substitui o print para achar onde tocar.
- Não acessível pela rede: continua só em `127.0.0.1`.

## Antiobjetivos

- Uma página web no celular controlar o app: continua sem cabeçalhos CORS e com o token em tempo constante; o token de debug não é gravado em lugar nenhum.
- Deixar o app de debug lento ou diferente do release no que se mede (o log em memória e a árvore só trabalham quando pedidos).
- Outro app do celular ligar a ponte: o token só entra pela pasta privada, escrita pelo adb.
- Quebrar o servidor do script: as rotas `/v1/*` e os 113 testes do `npm test` ficam como estão.

## Restrições

- O protocolo HTTP do app é TypeScript (`src/ts/bridge.mts`, ES2016, no `QJSEngine`; sem `TextDecoder`/`URL`), compilado para `src/ts/dist/bridge.mjs`, commitado; o C++ é só transporte (`BridgeServer`) e fachada (`ScriptBridge`, a `BridgeApp` de `src/ts/app.d.ts`).
- Tudo na thread da GUI (o `QJSEngine` do servidor já roda lá). O que é lento (ler `/proc`) é barato o bastante; nada grava em disco.
- QML fortemente tipado e as regras de C++ do projeto (Google style, clangd limpo, nenhum `reinterpret_cast`).
- Toda adição testada também pela tela (regra do usuário).

## Caminhos considerados

1. **Rotas `/debug/…` no servidor que já existe** (escolhido pelo usuário). Reaproveita porta, token, transporte, serviço e testes; as rotas e a fachada de debug são compiladas só no app de debug. Custo: os dois protocolos dividem o `bridge.mts`, em prefixos separados.
2. Um servidor de debug à parte, em C++, noutra porta: separação total, mas duplica o transporte e fura a regra de que o protocolo é TypeScript.
3. O depurador QML do Qt (`-qmljsdebugger`): lê a árvore, mas é um protocolo binário pesado, sem comandos do app nem toques.

## O desenho

### Quando existe e como liga

- Uma opção de CMake, `MEDIAPLAYER_DEBUG_BRIDGE`, **ligada só nos presets do app de debug** (`android-debug`, `android-relwithdebinfo`, `pc-android-debug`, `pc-android-relwithdebinfo`) e nos do Termux (`termux`, `termux-max`, `termux-preview`: no Termux:X11 e no Xvfb ela vem pelos argumentos da linha de comando, não pelo `devArgs`), e desligada no `android`, `android-max`, `android-ci-max`, `pc-android` e `linux-ci` (decisão do Claude: o tour X11 da nuvem é um build de release e segue com o `xdotool`). Ela define `MEDIAPLAYER_DEBUG_BRIDGE` para o C++ e põe as fontes de debug no alvo. No release nada disso é compilado.
- **O token chega pelo adb, não pelo `devArgs`** (escolha do usuário): a `PlayerActivity` é exportada, então qualquer app poderia abri-la com um `devArgs` próprio. O adb grava o token na pasta privada do app de debug, que só o `run-as` alcança (o app é depurável; outro app não tem como escrever lá): `adb shell run-as com.example.qtmediaplayer.debug sh -c 'echo <token> > files/debug-bridge.token'`. O `devArgs` só diz `--debug-bridge` (`am start -S -n com.example.qtmediaplayer.debug/com.example.qtmediaplayer.PlayerActivity --es devArgs "--debug-bridge"`); sem o arquivo, ou com um token curto (menos de 16 caracteres), a ponte não liga e a linha `bridge:` do log diz por quê. O servidor sobe mesmo com a opção do Image Board Helper desligada, **naquela execução**, e o token não vai para as `Preferences`. Nos builds do Termux, o arquivo fica em `$XDG_DATA_HOME/MediaPlayer/debug-bridge.token` (ou o caminho que o `--debug-bridge` receber).
- **Porta 8746** (decisão do Claude): o release pode estar rodando ao mesmo tempo com o servidor dele em 8745; o de debug não disputa a porta. Se 8746 estiver ocupada, a linha `bridge:` do log diz.
- **Desde 2026-12-08 são dois listeners** (o usuário): o servidor do script fica na 8745 nos três apps, com o token e a opção dele, e só responde `/v1/*`; a ponte de debug escuta à parte, ligada pelo `--debug-bridge` com o token do arquivo, e só responde `/debug/*` (o `routeOn()` do `bridge.mts`): o `.debug` na 8746, o `.reldebug` na 8747 (`OWL_RELDEBUG_BRIDGE_PORT`). O item abaixo era o desenho de 2026-11-18.
- **Um servidor só** (decisão do Claude, substituída em 2026-12-08): com a ponte de debug ligada, o `BridgeServer` do app de debug escuta em 8746 com o token de debug, em vez de 8745 com o salvo, e ignora a opção do Image Board Helper naquela execução; as rotas `/v1/*` respondem ali também, com o mesmo token. Ele recebe porta e token injetados (hoje são a constante `kPort` e as `Preferences`).
- **O serviço em primeiro plano sobe junto** (decisão do Claude), com a notificação dizendo "Debug bridge": sem ele o lmkd mata o app em segundo plano, que é onde ele vai passar a maior parte do tempo.
- O app já aberto ignora um `devArgs` novo (a activity é `singleTask`): o Claude abre com `am start -S`, que reinicia.
- **Como o Claude chega lá** (o usuário: "e você já conecta no app via adb"): o adb só grava o token e abre o app (`run-as` e `am start`); as chamadas HTTP vão direto, `curl -H 'Authorization: Bearer <token>' http://127.0.0.1:8746/debug/state`, porque o container roda no próprio celular e divide a rede com o Android (a ponte do script já foi testada assim). Do PC, `adb forward tcp:8746 tcp:8746` e o mesmo `curl`.

### Em segundo plano

O usuário: "você pode abrir o app até em segundo plano". Abrir sempre traz a activity à frente por um instante: o Android não inicia uma activity escondida, e o Qt só sobe com ela (um serviço sozinho sobe o processo sem o Qt, o `UnsatisfiedLinkError` do `PlaybackService` de 2026-11-18). O Claude abre e devolve o celular ao app em que o usuário estava. Depois disso o app segue vivo em segundo plano (`background_running`, e o `BridgeService` o mantém): **estado, log e comandos funcionam ali**. **A árvore e os toques pedem a janela visível**: sem a superfície o Qt Quick não faz o polish nem o layout, e as posições ficariam velhas; com a janela escondida essas rotas respondem 409 com o motivo, em vez de dados errados.

### As rotas (prefixo `/debug/`, JSON, `ok` em toda resposta, como `/v1`)

- `GET /debug/state`: `{ thumbs: { waiting, onScreen, probes, decoderLent, answersOpen, making, makingForMs }, memory: { rssKb, swapKb }, screen: { home: bool, homeTab, drawer: "" | "playlist" | "browser" | "settings" | …, playing: url, positionMs, durationMs } }`.
- `GET /debug/log?since=<seq>`: as linhas do log do app (as que passam pelo `qInfo`/`qWarning`/`qCritical` e as `console.*` do QML) guardadas numa fila circular de 500, cada uma com um número de sequência e a hora; `since` devolve só as mais novas. O manipulador encadeia o anterior (o logcat continua recebendo tudo).
- `GET /debug/tree`: os itens visíveis da janela (visíveis, opacidade > 0, dentro da janela), cada um com `type` (a classe do `metaObject`, ou o nome do componente QML), `objectName`, `name` (nome acessível), `text` (se tiver a propriedade), `x, y, w, h` em coordenadas da cena e `depth`. Limite de 2 000 itens (o que passar é dito, não cortado em silêncio).
- `POST /debug/tap {x, y}` ou `{objectName}` (o centro do primeiro visível com esse nome): um toque.
- `POST /debug/hold {x, y, ms}`: segurar `ms` (padrão 800).
- `POST /debug/drag {x1, y1, x2, y2, ms}`: arrastar em passos (como o `UiHarness::slide`, que passa do limiar de arrasto).
- `POST /debug/command {name, args}`: um da lista fixa abaixo; um nome fora dela dá 400.

Os toques entram como eventos de toque na `QQuickWindow` (os mesmos que o Android entrega), em coordenadas da cena, com o tempo de verdade entre pressionar e soltar. **A resposta vem na hora** (decisão do Claude): o `route()` é síncrono, na thread da GUI, e cada conexão é cortada em 5 s; esperar o gesto exigiria uma resposta adiada no transporte. A rota agenda o gesto e responde 202 com `endsInMs`; quem chamou espera esse tempo e lê `/debug/tree` ou `/debug/state`. Um gesto novo antes do fim do anterior dá 409. `ms` de 50 a 5 000.

### Os comandos (a lista começa assim; cada novo é uma linha)

- `home {tab}` — mostra a Home numa aba (`foryou`, `folders`, `playlists`).
- `drawer {which}` — abre `playlist`, `browser` ou `settings`; `which: ""` fecha.
- `showTab {tab}` — a aba da gaveta da playlist (`history`, `online`, `device` ou o número de uma playlist), como `MediaLists.showTab`.
- `scrollTo {objectName, index}` — rola a lista com aquele `objectName` até o item (o `positionViewAtIndex` dela).
- `play {url}` — como um toque num arquivo de fora (`PlayerSession.playOutside`).
- `redoThumbs` — o "Refazer miniaturas".
- `setPreference {name, value}` — uma propriedade do `Preferences` pelo nome (o meta-objeto), com o tipo dela.

Os comandos de navegação (`home`, `drawer`) chegam ao QML por um sinal do objeto de debug, que o `Main.qml` liga às funções que já existem (`showPlaylist`, `showBrowser`, `hideHome`…); os demais chamam o C++ direto.

### No código

- `src/ts/bridge.mts`: as rotas `/debug/*` num módulo próprio, `src/ts/debug.mts` (validação do JSON e as respostas), chamado pelo `routeTo` só quando a fachada tem a parte de debug (`app.debug` presente); sem ela, 404 como hoje.
- `src/ts/app.d.ts`: `BridgeApp.debug?: DebugApp`, com os métodos acima, tipados.
- C++: `src/debugbridge.{h,cpp}` (o `DebugApp`: estado, log, árvore, toques e comandos), compilado só com a opção; o `ScriptBridge` o expõe como `debug` ao `QJSEngine`. O log em memória: `src/debuglog.{h,cpp}` (o manipulador encadeado e a fila circular). O estado das miniaturas vem de um método novo do `ThumbService` que devolve os mesmos números da linha `thumbs:` (o `watch()` passa a usá-lo também).
- `main.cpp`: a opção `--debug-bridge` (só compilada com a opção), que liga o servidor com o token e a porta 8746.
- `Main.qml`: as ligações dos comandos de navegação (`Connections` no objeto de debug, que no release não existe: o `Main.qml` não pode depender dele, então o objeto é entregue como propriedade opcional e nulo no release).

### Testes

- `npm test` (`src/ts`): as rotas de debug com uma fachada falsa — formatos, 400 em JSON errado e em comando desconhecido, 404 sem a parte de debug, 401 sem token.
- `tests/tst_debugbridge.cpp`: o servidor de verdade com a fachada de debug, por sockets (como o `tst_scriptbridge`): `state`, `log` com `since`, um comando.
- `tests/tst_ui_debugbridge.cpp` (pela tela): carrega um QML com um botão e uma lista, pede `/debug/tree` e confere o botão e o retângulo; `POST /debug/tap {objectName}` aciona o botão; `drag` rola a lista; `scrollTo` mostra o item.
- O workflow `Tests` compila os testes com a opção ligada.

### Documentação

Uma seção curta no `CLAUDE.md` (como ligar, a porta, o token, um `curl` de exemplo) e o detalhe em `src/CLAUDE.md`.

## O que fica para quem constrói

- A forma exata de injetar o toque (`QTouchEvent` com o `QPointingDevice` de tela de toque, ou mouse sintetizado) — a que fizer os `TapHandler`/`DragHandler`/`Flickable` do app reagirem como ao dedo; os testes de tela decidem.
- Como achar o nome do componente QML de um item para o `type` (o `QQmlType` do meta-objeto, ou o nome da classe).
- O formato exato das horas no log.
