# OwlView: wiki

[Português](Home.md) · **English**

Media player for Android in Qt Quick (Qt 6.12) and Qt Multimedia (FFmpeg + MediaCodec). App **OwlView**, `com.rocha.owlview` (since 0.0.1; before that `com.example.qtmediaplayer`), Android 16+ (minSdk 36), arm64-v8a. The build tool is maestro (`JoaoRoch4/maestro-build`), and the `owl` stl (`JoaoRoch4/owl-stl`) is compiled from source into `.a` files (`cmake/owl.cmake`).

## Pages

- [Building](Compilando-en.md): on the phone (Termux), on the PC, in the cloud; presets, vcpkg, FFmpeg, signing.
- [Architecture](Arquitetura-en.md): how the C++, the QML and the Kotlin split the work.
- [Tests](Testes-en.md): Qt Test, UI tests, the cloud.
- [Image Board Helper](Image-Board-Helper-en.md): the userscript, the `intent://` links and the local server.
- [Debug bridge](Ponte-de-debug-en.md): driving the debug app over HTTP.
- [Code rules](Regras-de-codigo-en.md): style, typed QML, what never to do.

## Where these pages come from

The wiki is the repository's `docs/wiki/` folder, pushed to the GitHub wiki. The full rules and the history of each decision are in `CLAUDE.md`, `done.md` (the history) and `TODO.md` (what's left), at the root of the repository.
