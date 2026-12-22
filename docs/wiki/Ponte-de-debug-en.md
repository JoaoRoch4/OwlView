# Debug bridge

[Português](Ponte-de-debug.md) · **English**

All three apps (since 2026-12-14; before, only the debuggable ones) have `/debug/*` routes on a listener of their own, separate from the Image Board Helper server: `.debug` (`com.rocha.owlview.debug`) on port **8746**, `.reldebug` (`com.rocha.owlview.reldebug`) on **8747**, the release app (`com.rocha.owlview`) on **8748**, and the Termux:X11 build on 8746. They're for reading and driving the app without touching the screen, and come on with `--debug-bridge` in the `devArgs` extra. The token: in the debuggable apps, the file `run-as` wrote; without it (the release app), one the app draws. The address and token come out of `adb shell dumpsys activity service <package>/com.rocha.owlview.BridgeService` (`agent 127.0.0.1:<port> token=<token>`), which only the shell can run. The script server stays on 8745 in all three apps, turns on through its own option, and doesn't answer `/debug/*` (404), nor does the bridge answer `/v1/*` (since 2026-12-08).

## Turning it on

The token comes only from a file, never from the intent: the activity is exported, and a token in the intent would let another app in. The bridge turns on with `--debug-bridge`, whether the script server is on or not. For `.reldebug`, replace `.debug` with `.reldebug` in both commands and use port 8747.

```sh
adb shell run-as com.rocha.owlview.debug sh -c 'echo <token de 16+ caracteres> > files/debug-bridge.token'
adb shell am start -S -n com.rocha.owlview.debug/com.rocha.owlview.PlayerActivity --es devArgs "--debug-bridge"
```

## Using it

From the container or from Termux, which share the network with Android:

```sh
curl -s -H 'Authorization: Bearer <token>' http://127.0.0.1:8746/debug/state
```

| Route | What it does |
| --- | --- |
| `GET /debug/state` | The app's state |
| `GET /debug/log?since=N` | The log from line N on (out of the last 2000 that `AppLog` keeps) |
| `GET /debug/stream` | The log live, as text, line by line, until the connection closes; `?since=N` skips the lines already read |
| `GET /debug/tree` | The tree of visible items |
| `GET /debug/system` | The reports of Android there are, and what keeps them away (`missing`) |
| `GET /debug/system/<name>` | One report, as text, by Shizuku's shell: `logcat` (the system's lines about the app), `crashes`, `exits` (why the app ended), `memory`, `frames`, `threads`, `process`, `heat` |
| `POST /debug/tap` | Tap at `{x, y}` or on `{objectName}` |
| `POST /debug/hold` | Hold |
| `POST /debug/drag` | Drag `{x1, y1, x2, y2, ms}` |
| `POST /debug/command` | `{name, args}`: `home`, `drawer`, `showTab`, `scrollTo`, `play`, `redoThumbs`, `setPreference`, `level`, `log`, `threads`, `info` (the phone's hardware and APIs)… `help` lists them all |

With the app in the background, the state, the log and the commands respond; the tree and the taps return 409 until the window comes back.

The code is in `src/ts/debug.mts`, `src/connection/bridge/debugbridge.{h,cpp}`; the log comes from `AppLog` (`src/core/applog/`).
