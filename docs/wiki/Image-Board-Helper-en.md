# Image Board Helper

[Português](Image-Board-Helper.md) · **English**

[Image Board Helper](https://github.com/JoaoRoch4/ImageBoardHelper) is a userscript for Gelbooru-style boorus (Firefox for Android + Violentmonkey). Since version 1.14.0 it sends videos to this app in two ways: through `intent://` links and through a local HTTP server.

## Through `intent://` links

A video post's ☰ menu gets three buttons, each one an `intent://` link that Firefox hands to Android:

| Button | Mode |
| --- | --- |
| ▶ Media Player | `play`: plays the link |
| ⬇ App | `download`: downloads the video |
| ⚡ 1080p | `reduce`: downloads and converts to 1080p (only shown above 1920×1088) |

The contract: `ACTION_VIEW` on the video link, `type=video/*`, `package=com.example.qtmediaplayer` (the app from before OwlView; the script switches to `com.rocha.owlview` once OwlView has been checked on the phone) and the extra `S.com.example.qtmediaplayer.extra.MODE` (with `download` and `reduce`, also the post: `…extra.POST_URL`, `POST_SITE` and `POST_ID`). It lands in the manifest's **BROWSABLE** stream-link filter, the only kind Firefox opens. An intent doesn't carry the site as Referer, so this path downloads from the origin host, which is slower.

## Through the local server

In **Settings → Image Board Helper**, the app opens a server at an address only the phone reaches (off by default). The contract is the userscript's `types/qtmediaplayer.d.ts`, copied byte for byte into `src/ts/contract.d.ts`.

- The address (`127.x.y.z:port`) is drawn the first time the server starts, with Copy and New address buttons. The **Connect the script** button hands it to the script: it opens a page of the app's own in Firefox, where the script asks and keeps it. Typing it into the panel works too. It is the password as well: every request carries `Authorization: Bearer <address>`. It's never read from the URL, and the comparison takes the same time for any value.
- `GET /v1/status` → `{app, version, api: 1}`
- `POST /v1/download {url, referer?, title?, reduce, post?}` → 202 `{id}` (`post` is the image board post, with the tags when the script read them; a post the app already has isn't downloaded again)
- `GET /v1/download/<id>` → status, progress, file, error and, with `reduce`, the conversion
- `POST /v1/login {site, apiKey?, cookie?}` → `{apiKey, cookie}`: the board's API key and cookie, for the app's own requests to it (gallery-dl and the tags API)
- No CORS headers: a page can send the POST but can't read the response, and the address is the guard.

The server passes the site as Referer to yt-dlp, which allows using the fast video host; the intent stays as a fallback when the server doesn't respond.

### How it's built

- The protocol is TypeScript: `src/ts/bridge.mts`, compiled by `tsc` into `src/ts/dist/bridge.mjs` (committed, so the APK build doesn't need Node) and run in a `QJSEngine`, on a thread of its own.
- The C++ is only transport: `src/connection/bridge/bridgeserver.{h,cpp}` (what the screen sees), `bridgehost.{h,cpp}` (the network and the JS engine, each on its thread) and `src/connection/bridge/scriptbridge.cpp` (the bridge to `DownloadManager` and `ReduceManager`).
- `BridgeService.kt` is a foreground service that keeps the process alive while you're in Firefox; the notification shows what the last request did.

### Testing without the phone's screen

Run the native Termux build with `QT_QPA_PLATFORM=offscreen --scratch` and an `XDG_CONFIG_HOME` of its own whose `Rocha/MediaPlayer Scratch.conf` has `prefs/scriptBridge=true` and a known `prefs/bridgeAddress` (`127.4.5.6:18745`). Then:

```sh
curl -s -H 'Authorization: Bearer 127.4.5.6:18745' http://127.4.5.6:18745/v1/status
```
