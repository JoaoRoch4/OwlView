# Ponte de debug

**Português** · [English](Ponte-de-debug-en.md)

Os três apps têm rotas `/debug/*` num servidor próprio, à parte do servidor do Image Board Helper, e um não responde as rotas do outro (404). Elas servem para ler e conduzir o app sem tocar na tela. Nada é fixo: cada vez que a ponte liga, o app sorteia um endereço (`127.x.y.z`), uma porta e um token, só na memória, e só o shell do Android os lê (`dumpsys activity service <pacote>/com.rocha.owlview.BridgeService`), pelo adb ou pelo `rish` do Shizuku.

## Ligar

No app, a chave **Servidor de debug para agentes**, em Configurações → Image Board Helper. Ou, só para uma execução, pelo adb (aí o endereço é `127.0.0.1`, o único que o `adb forward` alcança):

```sh
adb shell am start -S -n com.rocha.owlview.debug/com.rocha.owlview.PlayerActivity --es devArgs "--debug-bridge"
```

## Usar

Do container ou do Termux, que dividem a rede com o Android, ou de um computador com o adb. O script acha o endereço e o token e faz o pedido (`-p <pacote>` para o `.debug` ou o `.reldebug`; `where` só mostra os dois):

```sh
tools/debug-bridge.sh state
tools/debug-bridge.sh command '{"name":"help"}'
```

| Rota | O que faz |
| --- | --- |
| `GET /debug/state` | O estado do app |
| `GET /debug/log?since=N` | O log a partir da linha N (das últimas 2000 que o `AppLog` guarda) |
| `GET /debug/stream` | O log ao vivo, em texto, linha a linha, até a conexão fechar; `?since=N` pula as linhas já lidas |
| `GET /debug/tree` | A árvore de itens visíveis |
| `GET /debug/system` | Os relatórios do Android que há, e o que falta para lê-los (`missing`) |
| `GET /debug/system/<nome>` | Um relatório, em texto, pelo ADB do próprio celular (pareado em Configurações → Permissões → ADB) ou pelo Shizuku: `logcat` (as linhas do sistema sobre o app), `crashes`, `exits` (por que o app saiu), `memory`, `frames`, `threads`, `process`, `heat` |
| `POST /debug/tap` | Toque em `{x, y}` ou `{objectName}` |
| `POST /debug/hold` | Segurar |
| `POST /debug/drag` | Arrastar `{x1, y1, x2, y2, ms}` |
| `POST /debug/command` | `{name, args}`: `home`, `drawer`, `showTab`, `scrollTo`, `play`, `redoThumbs`, `setPreference`, `level`, `log`, `threads`, `info` (o hardware e as APIs do celular)… O `help` lista todos |

O log ao vivo :

```sh
tools/debug-bridge.sh stream
```

Até 4 conexões dessas ao mesmo tempo; uma a mais fecha a mais antiga. Quem para de ler não gasta memória do app: as linhas esperam no anel de 2000, e uma linha diz quantas se perderam.

Com o app em segundo plano, o estado, o log e os comandos respondem; a árvore e os toques dão 409 até a janela voltar.

O código fica em `src/ts/debug.mts`, `src/connection/bridge/debugbridge.{h,cpp}`; o log vem do `AppLog` (`src/core/applog/`).
