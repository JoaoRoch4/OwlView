# OwlView: wiki

**Português** · [English](Home-en.md)

Player de mídia para Android em Qt Quick (Qt 6.12) e Qt Multimedia (FFmpeg + MediaCodec). App **OwlView**, `com.rocha.owlview` (desde a 0.0.1; antes `com.example.qtmediaplayer`), Android 16+ (minSdk 36), arm64-v8a. O build é o maestro (`JoaoRoch4/maestro-build`), e a stl `owl` (`JoaoRoch4/owl-stl`) é compilada do código em `.a` (`cmake/owl.cmake`).

## Páginas

- [Compilando](Compilando.md): no celular (Termux), no PC, na nuvem; presets, vcpkg, FFmpeg, assinatura.
- [Arquitetura](Arquitetura.md): como o C++, o QML e o Kotlin se dividem.
- [Testes](Testes.md): Qt Test, testes pela tela, a nuvem.
- [Image Board Helper](Image-Board-Helper.md): o userscript, os links `intent://` e o servidor local.
- [Ponte de debug](Ponte-de-debug.md): conduzir o app de debug por HTTP.
- [Regras de código](Regras-de-codigo.md): estilo, QML tipado, o que nunca fazer.

## De onde vêm estas páginas

A wiki é a pasta `docs/wiki/` do repositório, empurrada para a wiki do GitHub. As regras completas e o histórico de cada decisão ficam no `CLAUDE.md`, no `done.md` (o histórico) e no `TODO.md` (o que falta), na raiz do repositório.
