# Image Board Helper

**Português** · [English](Image-Board-Helper-en.md)

O [Image Board Helper](https://github.com/JoaoRoch4/ImageBoardHelper) é um userscript para boorus no estilo Gelbooru (Firefox para Android + Violentmonkey). Desde a versão 1.14.0 ele manda vídeos para este app de dois jeitos: por links `intent://` e por um servidor HTTP local.

## Pelos links `intent://`

O menu ☰ de um post de vídeo ganha três botões, cada um um link `intent://` que o Firefox entrega ao Android:

| Botão | Modo |
| --- | --- |
| ▶ Media Player | `play`: toca o link |
| ⬇ App | `download`: baixa o vídeo |
| ⚡ 1080p | `reduce`: baixa e converte para 1080p (só aparece acima de 1920×1088) |

O contrato: `ACTION_VIEW` no link do vídeo, `type=video/*`, `package=com.example.qtmediaplayer` (o app de antes do OwlView; o script troca para `com.rocha.owlview` depois que o OwlView for conferido no celular) e o extra `S.com.example.qtmediaplayer.extra.MODE` (com `download` e `reduce`, também o post: `…extra.POST_URL`, `POST_SITE` e `POST_ID`). Ele cai no filtro **BROWSABLE** de links de stream do manifesto, o único tipo que o Firefox abre. Um intent não leva o site como Referer, então esse caminho baixa do host de origem, mais lento.

## Pelo servidor local

Em **Configurações → Image Board Helper**, o app abre um servidor num endereço que só o celular alcança (desligado por padrão). O contrato é o `types/qtmediaplayer.d.ts` do userscript, copiado byte a byte em `src/ts/contract.d.ts`.

- O endereço (`127.x.y.z:porta`) é sorteado na primeira vez que o servidor liga, com os botões Copiar e Novo endereço. O botão **Conectar o script** o leva ao script: abre no Firefox uma página do próprio app, onde o script pergunta e o guarda. Também dá para digitá-lo no painel. Ele é também a senha: todo pedido leva `Authorization: Bearer <endereço>`. Ele nunca é lido da URL, e a comparação leva o mesmo tempo para qualquer valor.
- `GET /v1/status` → `{app, version, api: 1}`
- `POST /v1/download {url, referer?, title?, reduce, post?}` → 202 `{id}` (`post` é o post do image board, com as tags quando o script as leu; um post que o app já tem não é baixado de novo)
- `GET /v1/download/<id>` → status, progresso, arquivo, erro e, com `reduce`, a conversão
- `POST /v1/login {site, apiKey?, cookie?}` → `{apiKey, cookie}`: a chave da API e o cookie do board, para os pedidos do próprio app a ele (o gallery-dl e a API de tags)
- Nenhum cabeçalho CORS: uma página pode mandar o POST, mas não lê a resposta, e o endereço é a guarda.

O servidor passa o site como Referer ao yt-dlp, o que permite usar o host rápido de vídeo; o intent fica de reserva quando ele não responde.

### Como é feito

- O protocolo é TypeScript: `src/ts/bridge.mts`, compilado pelo `tsc` em `src/ts/dist/bridge.mjs` (commitado, para o build do APK não precisar de Node) e rodado num `QJSEngine`, numa thread só dele.
- O C++ é só transporte: `src/connection/bridge/bridgeserver.{h,cpp}` (o que a tela vê), `bridgehost.{h,cpp}` (a rede e o motor JS, cada um na sua thread) e `src/connection/bridge/scriptbridge.cpp` (a ponte para o `DownloadManager` e o `ReduceManager`).
- O `BridgeService.kt` é um foreground service que mantém o processo vivo enquanto você está no Firefox; a notificação mostra o que o último pedido fez.

### Testar sem a tela do celular

Rode o build do Termux nativo com `QT_QPA_PLATFORM=offscreen --scratch` e um `XDG_CONFIG_HOME` próprio cujo `Rocha/MediaPlayer Scratch.conf` tenha `prefs/scriptBridge=true` e um `prefs/bridgeAddress` conhecido (`127.4.5.6:18745`). Depois:

```sh
curl -s -H 'Authorization: Bearer 127.4.5.6:18745' http://127.4.5.6:18745/v1/status
```
