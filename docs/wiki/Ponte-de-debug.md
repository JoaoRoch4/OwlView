# Ponte de debug

O app de debug (`com.example.qtmediaplayer.debug`, os presets com `MEDIAPLAYER_DEBUG_BRIDGE`, e o build do Termux:X11) tem rotas `/debug/*` no mesmo servidor do Image Board Helper, na porta **8746**. Elas servem para ler e conduzir o app sem tocar na tela. No app de release as rotas não existem (404).

## Ligar

O token vem só de um arquivo, nunca do intent: a activity é exportada, e um token no intent deixaria outro app entrar.

```sh
adb shell run-as com.example.qtmediaplayer.debug sh -c 'echo <token de 16+ caracteres> > files/debug-bridge.token'
adb shell am start -S -n com.example.qtmediaplayer.debug/com.example.qtmediaplayer.PlayerActivity --es devArgs "--debug-bridge"
```

## Usar

Do container ou do Termux, que dividem a rede com o Android:

```sh
curl -s -H 'Authorization: Bearer <token>' http://127.0.0.1:8746/debug/state
```

| Rota | O que faz |
| --- | --- |
| `GET /debug/state` | O estado do app |
| `GET /debug/log?since=N` | O log a partir da linha N |
| `GET /debug/tree` | A árvore de itens visíveis |
| `POST /debug/tap` | Toque em `{x, y}` ou `{objectName}` |
| `POST /debug/hold` | Segurar |
| `POST /debug/drag` | Arrastar `{x1, y1, x2, y2, ms}` |
| `POST /debug/command` | `{name, args}`: `home`, `drawer`, `showTab`, `scrollTo`, `play`, `redoThumbs`, `setPreference` |

Com o app em segundo plano, o estado, o log e os comandos respondem; a árvore e os toques dão 409 até a janela voltar.

O código fica em `src/ts/debug.mts`, `src/debugbridge.{h,cpp}` e `src/debuglog.{h,cpp}`.
