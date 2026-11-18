# O servidor do Image Board Helper, com o protocolo em TypeScript — design

2026-11-18. Conversa com o usuário nesta data; desenho aprovado ("aprovo, pode seguir").

## A intenção

O Image Board Helper (o userscript, `JoaoRoch4/ImageBoardHelper`) fala com o app por um link de intent: só de ida, sem o Referer do site (o app recebe o servidor lento do rule34) e sem saber o que aconteceu depois. O lado do script de um servidor no app existe desde 2026-11-14 (`appBridge`, desligado por padrão: `POST /v1/download` a `127.0.0.1:8745` com um token, o progresso acompanhado de lá, o intent como reserva); o contrato está no `types/qtmediaplayer.d.ts` dele. O lado do app ficou parado na branch `script-bridge` (6 commits de 2026-11-14, nunca compilados, rebaseados no `main` em 2026-11-18). O usuário pediu para terminá-lo, com uma mudança: **o lado do app na comunicação com o script é um módulo TypeScript em `src/ts/`** ("cria um módulo ts em src/ts para lidar com a comunicação com o script"), escolhido sabendo que contraria a regra "QML só para UI, lógica em C++".

O que se ganha: o protocolo dos dois lados escrito na mesma língua e checado pelos mesmos tipos, que hoje só existem do lado do script.

## Objetivos

- O script, com o `appBridge` ligado e o token colado, baixa pelo app com o servidor rápido e o Referer do site, e acompanha o progresso e a conversão sem sair do Firefox.
- O protocolo (o HTTP mínimo, o token, as rotas, a validação do JSON, as respostas) vive em `src/ts/`, tipado pelo mesmo contrato do script.
- Tudo testado: o TS sozinho, a ponte C++↔JS com o servidor de verdade, e a seção das Configurações pela tela.

## Fora do escopo

- Rotas novas além das três do contrato (`GET /v1/status`, `POST /v1/download`, `GET /v1/download/<id>`).
- Mudanças no script: o lado dele está pronto e não muda.
- TLS. O servidor escuta só em `127.0.0.1`; o que guarda a porta é o token.

## O que seria um fracasso mesmo funcionando

- Uma página qualquer conseguir mandar o app baixar algo: sem o token certo, nada acontece.
- O servidor responder com cabeçalhos CORS ou aceitar `OPTIONS`: uma página poderia ler as respostas.
- O build do APK passar a exigir Node, aqui ou na nuvem.
- O app travar ou dar ANR por causa do servidor (nada de disco nem espera longa na thread da GUI).

## Abordagens consideradas

1. **O protocolo em TS num `QJSEngine` do `ScriptBridge` (a escolhida).** O C++ fica só com o transporte; o TS parseia, confere o token, roteia, valida e serializa. Mantém o QML fora, e o TS é testável sozinho no Node.
2. **O TS no QML** (`import` de um `.mjs` no `Main.qml`, o `ScriptBridge` emitindo um sinal por pedido). Descartada: põe o QML no caminho de toda requisição, contra a regra do app de que o QML só mostra e repassa toques, e amarra o servidor à janela.
3. **Manter o protocolo em C++** (`bridgeprotocol`, 433 linhas, como a branch tinha). Descartada pelo usuário: ele quer o lado do app em TS.

## O desenho

**C++ (`ScriptBridge`) — só o transporte.** O `QTcpServer` em `127.0.0.1:8745`, ligado e desligado pela opção (`Preferences.scriptBridge`); por conexão, junta os bytes que chegam, entrega ao TS e escreve o que ele devolve; o limite de tempo por conexão; o `BridgeService` (a notificação fixa que mantém o app acordado no segundo plano enquanto a opção está ligada); o log de uma linha por pedido. Nada de JSON nem de rota no C++.

**TS (`src/ts/`) — o protocolo.**
- `contract.d.ts`: **o mesmo texto** do `types/qtmediaplayer.d.ts` do script (as interfaces `AppStatus`, `AppDownloadRequest`, `AppDownloadQueued`, `AppDownloadState`, `AppError`). Uma cópia em cada repositório, porque o build de um projeto não lê a pasta do outro (regra do `~/CLAUDE.md`); o Tests do app confere que a cópia é igual à do `main` do script no GitHub (público).
- `app.d.ts`: a fachada que o C++ entrega ao TS, tipada: `version()`, `queueDownload(order)`, `downloadState(id)` (sobre o `DownloadManager` e o `ReduceManager`), e o que o motor JS do Qt não tem (decodificar e codificar UTF-8).
- `bridge.ts`: o leitor incremental do pedido (cabeçalho até a linha em branco, `Content-Length`, limites de 8 KiB no cabeçalho e 64 KiB no corpo, sem chunked), `handle(request, token, app)` com a ordem de hoje (métodos além de GET e POST recusados primeiro, depois o token comparado em tempo constante, depois a rota) e a resposta em HTTP/1.1 (`Content-Type: application/json`, `Cache-Control: no-store`, `Connection: close`, nunca CORS).
- Os bytes atravessam a fronteira como strings Latin-1 (um caractere por byte), para os tamanhos do HTTP baterem; o corpo JSON é decodificado de UTF-8 pela fachada.
- Só sintaxe que se apaga (como no script) e alvo ES2020, o que o motor V4 do Qt roda.

**Build.** O `tsc` (TS 7, estrito) gera `src/ts/dist/bridge.mjs`, **commitado**, como o `.user.js` do script: o build do APK, no Termux ou na nuvem, não precisa de Node. O `CMakeLists.txt` põe o `.mjs` como recurso Qt, e o `ScriptBridge` o carrega com `QJSEngine::importModule(":/ts/bridge.mjs")` (um engine só, na thread da GUI, criado quando o servidor liga). O Tests da nuvem roda o `tsc` e falha se o `.mjs` commitado não for o que os fontes geram.

**Testes.**
- `src/ts/*.test.ts` com `node:test` (o Node 24 roda TS que só apaga tipos): o leitor (pedaços de qualquer tamanho, LF sozinho, limites), o token, cada rota e cada erro (400, 401, 404, 405, 413, 500), as formas das respostas contra o contrato. Um job novo no `tests.yml`.
- `tests/tst_scriptbridge.cpp`, reduzido ao transporte: o servidor de verdade com o `.mjs` de verdade, pedidos por um `QTcpSocket`, e a fachada sobre um `DownloadManager` de teste. É ele que prova que o motor V4 roda o que o `tsc` gerou.
- `tests/tst_ui_scriptbridge.cpp` (a regra do app: toda adição testada pela tela): a seção Image Board Helper como componente próprio (`ScriptBridgeSettings.qml`, que o `SettingsPanel` usa), com um `ScriptBridge` de verdade: ligar a chave põe o servidor a escutar, o token aparece, Copiar o põe na área de transferência, Novo token troca e o antigo deixa de valer.

**A notificação fixa** (o usuário, 2026-11-18: "cria notificação fixa que mostra o status da conexão, que também ajuda o app a ficar ligado"). O `BridgeService` é o serviço em primeiro plano (`specialUse`) que a mantém. Medido no mesmo dia: o app em segundo plano não é congelado (o `cached_apps_freezer` deste celular está desligado), é **morto pelo lmkd** como processo em cache (`LOW_MEMORY`, importância 400). As isenções que o Shizuku daria já existem (lista branca de bateria, `RUN_ANY_IN_BACKGROUND`, standby 5), e o shell não muda a prioridade de morte de outro processo. O que protege é o serviço, que sobe o app para a importância 125. A notificação mostra:
- título "Servidor do Image Board Helper";
- texto com o estado: "Esperando o script" até o primeiro pedido; depois, o último ("Download recebido", "Progresso consultado", "Token errado recusado"…) e quantos downloads pedidos pelo script estão em andamento; o erro, se a porta não abriu;
- a hora do último contato (`setWhen`, que o Android mostra como "2 min");
- atualizada por `NotificationManager.notify()` com o mesmo id (vale com o app em segundo plano, onde um novo `startForegroundService` seria recusado), no máximo uma vez por segundo, sem som. O texto é montado no C++ (`tr()`, inglês e português), a partir do que o transporte já sabe de cada pedido.

**O que sai:** `src/bridgeprotocol.{h,cpp}` e a parte do `tst_scriptbridge` que testava o protocolo em C++ (vira o teste do TS).

**Criptografia:** nenhuma biblioteca nova. O token já sai de `QRandomGenerator::system()` (32 bytes do gerador seguro do sistema, base64url); a comparação em tempo constante são poucas linhas de TS; sem TLS. O usuário ofereceu o BoringSSL do vcpkg caso precise; por este desenho não precisa.

## O que fica para quem constrói

- Os nomes exatos das funções exportadas pelo `bridge.mjs` e da fachada.
- Como o `tsc` é chamado no CI (o `typescript` do npm no job novo).
- A regra do app ("QML só para UI, lógica em C++") ganha a exceção no `CLAUDE.md` da raiz: o protocolo do servidor do script é TS, rodando num `QJSEngine` fora do QML.

## Depois

- O APK sai do Build APK da nuvem e é instalado pelo `./buildApk.py -g` (pedido do usuário). No celular, pelo adb: ligar a opção, conferir a notificação fixa, `curl` nas três rotas com o token, e o painel do script com o token (⬇ App e ⚡ 1080p).
- Merge no `main` do app só com tudo verde na nuvem.
