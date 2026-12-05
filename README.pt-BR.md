# OwlView

**Português** · [English](README.md)

Player de vídeo, música e imagens para Android, feito em **Qt Quick** (Qt 6.12) com **Qt Multimedia** sobre o FFmpeg e a decodificação por hardware do MediaCodec. Começou como o [demo de media player do Qt](https://doc.qt.io/qt-6/qtdoc-demos-mediaplayer-example.html) (qtdoc v6.12.0) e virou um app completo: tela inicial com a mídia do aparelho, playlists, histórico, downloads de links, conversão de vídeos pesados para 1080p e um servidor local para o userscript [Image Board Helper](docs/wiki/Image-Board-Helper.md).

OwlView · `com.rocha.owlview` · Android 16+ (minSdk 36) · arm64-v8a · tema escuro Material · interface em inglês e português do Brasil.

## Recursos

- **Tela inicial** com as mídias do armazenamento (Para você, Pastas, Playlists), em Masonry, linha dupla, uma coluna ou lista; ordenação por nome, data, tamanho, tipo ou embaralhada; busca em toda a mídia. Um trilho lateral leva às seções e se esconde sozinho.
- **Playlists**: várias, em abas, com o **Histórico** (o que tocou), o **Online** (os links vistos) e o **Dispositivo**. Arrastar para reordenar, renomear, apagar, importar e exportar M3U.
- **Prévia ao segurar** uma miniatura: o vídeo toca nela, e deslizar o dedo o move até as pontas; o vídeo aberto em seguida começa ali, com um botão para voltar.
- **Reprodução** que lembra onde parou em cada arquivo, reabre a fila pausada, gira a tela pelo formato do vídeo, tem zoom com pinça e gestos no vídeo (dois toques nas laterais pulam, segurar acelera para 2×, arrastar de lado busca, deslizar troca de arquivo) e prévia da cena ao arrastar a barra.
- **Imagens** (inclusive AVIF, JPEG XL, HEIF e RAW) mostradas no lugar do vídeo; imagens longas (tiras de webtoon) na largura da tela, roladas para baixo.
- **Links**: abrir uma URL, receber links de outros apps e baixar vídeos pelo yt-dlp (youtubedl-android), em segundo plano.
- **Conversão para 1080p**: vídeos acima do que o decodificador de hardware toca liso são convertidos para H.264 1080p pelo MediaCodec, perguntando antes ou sozinhos.
- **Image Board Helper**: links `intent://` e um servidor HTTP em `127.0.0.1:8745` (token, opcional, desligado por padrão) para o userscript mandar vídeos de boorus direto para o app.
- **Aparência**: tudo em camadas, com o conteúdo na tela inteira e barras, cabeçalhos e o trilho flutuando por cima, em vidro e com sombra; barra de controles fixa ou flutuante; nenhum preto puro.
- **Voltar** do Android que volta pelo caminho feito: reabre a gaveta ou o painel anterior e só sai do app pela tela inicial.

## Compilar

O build roda **no próprio celular**, no Termux nativo (Qt 6.12 do Termux, NDK r30, vcpkg), ou num PC Fedora, ou na nuvem (GitHub Actions). O caminho de sempre:

```sh
./buildApk.py              # compila, assina, instala pelo adb e abre
./buildApk.py -C           # e roda as verificações (pyright, qmllint, clangd, clang-tidy)
./buildApk.py -g           # o GitHub Actions compila; o celular só assina e instala
./buildApk.py -t           # versão Linux para o Termux:X11 (build/build-termux/), aberta por ./run-termux.sh
./buildApk.py --usage      # todas as opções, com exemplos
```

Detalhes (presets, vcpkg, FFmpeg próprio, chaves, blocos unity, PC e Android Studio): [wiki: Compilando](docs/wiki/Compilando.md).

## Codespaces

Este repositório inclui `.devcontainer/devcontainer.json` para abrir um Codespace com ferramentas básicas de desenvolvimento.

- As configurações de editor usam caminhos relativos ao workspace (`${workspaceFolder}`).
- A instalação de ferramentas roda em `.devcontainer/install-tools.sh` via `postCreateCommand`.

Depois de criar o Codespace, aguarde o `postCreateCommand` terminar para ter os pacotes e extensões prontos.

## Testes

Um executável Qt Test por `tests/tst_<nome>.cpp`, inclusive testes **pela tela**, que carregam o QML de verdade e tocam, seguram e arrastam como o usuário. Rodam na nuvem a cada push que mexe em `src/` ou `tests/` (workflow `Tests`). O protocolo em TypeScript tem os seus testes em `src/ts` (`npm test`). Veja [wiki: Testes](docs/wiki/Testes.md).

## Estrutura

| Pasta | O que tem |
| --- | --- |
| `src/` | O C++: sessão de reprodução, listas, miniaturas, downloads, conversões, servidores |
| `src/ts/` | O protocolo do servidor do Image Board Helper e da ponte de debug, em TypeScript |
| `MediaPlayer/`, `MediaControls/`, `Config/` | Os módulos QML: janela e telas, barra de reprodução, tema |
| `android/` | Manifesto, Gradle e o Java/Kotlin (activity, foreground services) |
| `ports/`, `triplets/` | Overlays do vcpkg (o FFmpeg próprio com mbedTLS) |
| `buildapk/` | O script de build (`buildApk.py` é só o lançador) |
| `tests/` | Os testes Qt Test |
| `docs/` | Wiki, specs, planos e handoffs de design |

A arquitetura em uma página: [wiki: Arquitetura](docs/wiki/Arquitetura.md). Índice de todos os arquivos: [`docs/file-index.md`](docs/file-index.md).

## Licença

BSD-3-Clause (o código do demo do Qt e o deste projeto), com estas exceções:

- `src/reduce/` (o motor do VideoReducer) é MIT.
- O FFmpeg compilado pelo projeto é LGPL-2.1-or-later.
- A LibRaw é linkada estaticamente sob `LGPL-2.1-only OR CDDL-1.0`: quem distribuir o APK precisa entregar junto as fontes e os objetos dela, ou seguir a CDDL.
- O ícone do launcher usa o logo do Qt, uma marca registrada: confira as diretrizes de uso do Qt antes de publicar.

Os textos das licenças estão em [`LICENSES/`](LICENSES).
