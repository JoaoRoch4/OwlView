# Ponte de debug

**Português** · [English](Ponte-de-debug-en.md)

Os três apps (desde 2026-12-14; antes só os depuráveis) têm rotas `/debug/*` num listener próprio, à parte do servidor do Image Board Helper: o `.debug` (`com.rocha.owlview.debug`) na porta **8746**, o `.reldebug` (`com.rocha.owlview.reldebug`) na **8747**, o release (`com.rocha.owlview`) na **8748**, e o build do Termux:X11 na 8746. Elas servem para ler e conduzir o app sem tocar na tela, e ligam com o `--debug-bridge` no extra `devArgs`. O token: nos depuráveis, o arquivo que o `run-as` gravou; sem ele (o release), um que o app sorteia. O endereço e o token saem por `adb shell dumpsys activity service <pacote>/com.rocha.owlview.BridgeService` (`agent 127.0.0.1:<porta> token=<token>`), que só o shell roda. O servidor do script continua na 8745 nos três apps, liga pela opção dele, e não responde `/debug/*` (404), nem a ponte responde `/v1/*` (desde 2026-12-08).

## Ligar

O token vem só de um arquivo, nunca do intent: a activity é exportada, e um token no intent deixaria outro app entrar. A ponte liga com o `--debug-bridge`, esteja o servidor do script ligado ou não. No `.reldebug`, troque `.debug` por `.reldebug` nos dois comandos e use a porta 8747.

```sh
adb shell run-as com.rocha.owlview.debug sh -c 'echo <token de 16+ caracteres> > files/debug-bridge.token'
adb shell am start -S -n com.rocha.owlview.debug/com.rocha.owlview.PlayerActivity --es devArgs "--debug-bridge"
```

## Usar

Do container ou do Termux, que dividem a rede com o Android:

```sh
curl -s -H 'Authorization: Bearer <token>' http://127.0.0.1:8746/debug/state
```

| Rota | O que faz |
| --- | --- |
| `GET /debug/state` | O estado do app |
| `GET /debug/log?since=N` | O log a partir da linha N (das últimas 2000 que o `AppLog` guarda) |
| `GET /debug/stream` | O log ao vivo, em texto, linha a linha, até a conexão fechar; `?since=N` pula as linhas já lidas |
| `GET /debug/tree` | A árvore de itens visíveis |
| `GET /debug/system` | Os relatórios do Android que há, e o que falta para lê-los (`missing`) |
| `GET /debug/system/<nome>` | Um relatório, em texto, pelo shell do Shizuku: `logcat` (as linhas do sistema sobre o app), `crashes`, `exits` (por que o app saiu), `memory`, `frames`, `threads`, `process`, `heat` |
| `POST /debug/tap` | Toque em `{x, y}` ou `{objectName}` |
| `POST /debug/hold` | Segurar |
| `POST /debug/drag` | Arrastar `{x1, y1, x2, y2, ms}` |
| `POST /debug/command` | `{name, args}`: `home`, `drawer`, `showTab`, `scrollTo`, `play`, `redoThumbs`, `setPreference`, `level`, `log`, `threads`, `info` (o hardware e as APIs do celular)… O `help` lista todos |

O log ao vivo (o `-N` mostra cada linha assim que chega):

```sh
curl -sN -H 'Authorization: Bearer <token>' http://127.0.0.1:8746/debug/stream
```

Até 4 conexões dessas ao mesmo tempo; uma a mais fecha a mais antiga. Quem para de ler não gasta memória do app: as linhas esperam no anel de 2000, e uma linha diz quantas se perderam.

Com o app em segundo plano, o estado, o log e os comandos respondem; a árvore e os toques dão 409 até a janela voltar.

O código fica em `src/ts/debug.mts`, `src/connection/bridge/debugbridge.{h,cpp}`; o log vem do `AppLog` (`src/core/applog/`).
