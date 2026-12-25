# Debug bridge

[Português](Ponte-de-debug.md) · **English**

All three apps have `/debug/*` routes on a server of their own, separate from the Image Board Helper one, and neither answers the other's routes (404). They're for reading and driving the app without touching the screen. Nothing is fixed: each time the bridge is turned on, the app draws an address (`127.x.y.z`), a port and a token, kept in memory only, and only Android's shell can read them (`dumpsys activity service <package>/com.rocha.owlview.BridgeService`), through Shizuku's `rish` or adb.

## Turning it on

In the app, the **Debug server for agents** switch, in Settings → Image Board Helper. Or, for one run only, by adb (the address is then `127.0.0.1`, the only one `adb forward` reaches):

```sh
adb shell am start -S -n com.rocha.owlview.debug/com.rocha.owlview.PlayerActivity --es devArgs "--debug-bridge"
```

## Using it

From the container or Termux, which share the network with Android, or from a computer with adb. The script finds the address and the token and makes the request (`-p <package>` for `.debug` or `.reldebug`; `where` only shows the two):

```sh
tools/debug-bridge.sh state
tools/debug-bridge.sh command '{"name":"help"}'
```

| Route | What it does |
| --- | --- |
| `GET /debug/state` | The app's state |
| `GET /debug/log?since=N` | The log from line N on (out of the last 2000 that `AppLog` keeps) |
| `GET /debug/stream` | The log live, as text, line by line, until the connection closes; `?since=N` skips the lines already read |
| `GET /debug/tree` | The tree of visible items |
| `GET /debug/system` | The reports of Android there are, and what keeps them away (`missing`) |
| `GET /debug/system/<name>` | One report, as text, by the phone's own ADB (paired in Settings → Permissions → ADB) or by Shizuku: `logcat` (the system's lines about the app), `crashes`, `exits` (why the app ended), `memory`, `frames`, `threads`, `process`, `heat` |
| `POST /debug/tap` | Tap at `{x, y}` or on `{objectName}` |
| `POST /debug/hold` | Hold |
| `POST /debug/drag` | Drag `{x1, y1, x2, y2, ms}` |
| `POST /debug/command` | `{name, args}`: `home`, `drawer`, `showTab`, `scrollTo`, `play`, `redoThumbs`, `setPreference`, `level`, `log`, `threads`, `info` (the phone's hardware and APIs)… `help` lists them all |

With the app in the background, the state, the log and the commands respond; the tree and the taps return 409 until the window comes back.

The code is in `src/ts/debug.mts`, `src/connection/bridge/debugbridge.{h,cpp}`; the log comes from `AppLog` (`src/core/applog/`).
