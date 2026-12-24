# OwlView

**Português** · [English](README.md)

Player de vídeo, música e imagens para Android, feito em **Qt Quick** (Qt 6.12) com **Qt Multimedia** sobre o FFmpeg e a decodificação por hardware do MediaCodec. Começou como o [demo de media player do Qt](https://doc.qt.io/qt-6/qtdoc-demos-mediaplayer-example.html) (qtdoc v6.12.0) e virou um app completo: tela inicial com a mídia do aparelho, playlists, histórico, busca por tags, downloads de links, conversão de vídeos pesados para 1080p e um servidor local para o userscript [Image Board Helper](docs/wiki/Image-Board-Helper.md).

OwlView · `com.rocha.owlview` · versão no [`VERSION`](VERSION) · Android 16+ (minSdk 36) · arm64-v8a · tema escuro Material · interface em inglês e português do Brasil.

## Recursos

- **Tela inicial** com as mídias do armazenamento (Para você, Pastas, Playlists), em Masonry, linha dupla, uma coluna ou lista; ordenação por nome, data, tamanho, tipo ou embaralhada; busca em toda a mídia. Um trilho lateral leva às seções e se esconde sozinho.
- **Busca e tags**: os títulos e as tags das mídias ficam num banco SQLite (FTS5), pesquisado fora da thread da interface; uma janela de tags lista cada tag com a contagem e a inclui ou exclui da busca; as buscas podem ser salvas. As tags de arquivos que já estão no celular podem ser buscadas depois (pela API do rule34).
- **Playlists**: várias, em abas, com o **Histórico** (o que tocou), o **Online** (os links vistos) e o **Dispositivo**. Arrastar para reordenar, renomear, apagar, importar e exportar M3U.
- **Prévia ao segurar** uma miniatura: o vídeo toca nela, e deslizar o dedo o move até as pontas; o vídeo aberto em seguida começa ali, com um botão para voltar.
- **Reprodução** que lembra onde parou em cada arquivo, reabre a fila pausada, gira a tela pelo formato do vídeo, tem zoom com pinça e gestos no vídeo (dois toques nas laterais pulam, segurar acelera para 2×, arrastar de lado busca, deslizar troca de arquivo) e prévia da cena ao arrastar a barra.
- **Imagens** (inclusive AVIF, JPEG XL, HEIF e RAW) mostradas no lugar do vídeo; imagens longas (tiras de webtoon) na largura da tela, roladas para baixo.
- **Janela de informações**: o que um arquivo tem (formato, fluxos, metadados, tags), lido fora da thread da interface; um toque numa linha a copia.
- **Links**: abrir uma URL, receber links de outros apps e baixar em segundo plano, vídeos pelo yt-dlp (youtubedl-android) e posts de image boards pelo gallery-dl.
- **Conversão para 1080p**: vídeos acima do que o decodificador de hardware toca liso são convertidos para H.264 1080p pelo MediaCodec, perguntando antes ou sozinhos.
- **Image Board Helper**: links `intent://` e um servidor HTTP só no celular, num endereço que o app sorteia (opcional, desligado por padrão) para o userscript mandar posts de boorus, com as tags, direto para o app.
- **Aparência**: tudo em camadas, com o conteúdo na tela inteira e barras, cabeçalhos e o trilho flutuando por cima, em vidro e com sombra; barra de controles fixa ou flutuante; nenhum preto puro.
- **Voltar** do Android que volta pelo caminho feito: reabre a gaveta ou o painel anterior e só sai do app pela tela inicial.

## Compilar

O build roda **no próprio celular**, no Termux nativo (Qt 6.12.1 do Termux, NDK r30, vcpkg, LLVM 23), ou num PC Fedora, ou na nuvem (GitHub Actions). Quem conduz é o **maestro** ([JoaoRoch4/maestro-build](https://github.com/JoaoRoch4/maestro-build)), uma ferramenta à parte que ficou com as letras do antigo `buildApk.py` (que saiu deste repositório em 2026-12-05):

```sh
maestro B                  # compila, assina, instala pelo adb e abre
maestro B -C               # e roda as verificações; um achado para antes de instalar
maestro B -g               # o GitHub Actions compila; o celular só assina e instala
maestro B -A               # o app, o .debug e o .reldebug lado a lado, nenhum aberto
maestro B -t               # versão Linux para o Termux:X11 (build/build-termux/), aberta por ./run-termux.sh
maestro help               # todas as opções; maestro usage: os comandos e exemplos
```

Do container Fedora no Termux, ponha `native` na frente (`native maestro B`). Todas as pastas de build ficam em `build/` (`build/build-no-op` é a do preset `android` de todo dia). As bibliotecas do app vêm do vcpkg ([`vcpkg.json`](vcpkg.json)). A **owl**, a biblioteca C++ do autor ([JoaoRoch4/owl-stl](https://github.com/JoaoRoch4/owl-stl)), é compilada do código em arquivos `.a` (`cmake/owl.cmake`).

Detalhes (presets, vcpkg, FFmpeg próprio, chaves, blocos unity, PC e Android Studio): [wiki: Compilando](docs/wiki/Compilando.md).

## Codespaces

Este repositório inclui `.devcontainer/devcontainer.json` para abrir um Codespace com ferramentas básicas de desenvolvimento.

- As configurações de editor usam caminhos relativos ao workspace (`${workspaceFolder}`).
- A instalação de ferramentas roda em `.devcontainer/install-tools.sh` via `postCreateCommand`.

Depois de criar o Codespace, aguarde o `postCreateCommand` terminar para ter os pacotes e extensões prontos.

## Testes

`tests/` é um projeto CMake próprio: um executável Qt Test por `tests/tst_<nome>.cpp`, inclusive testes **pela tela** (`tst_ui_<nome>.cpp`), que carregam o QML de verdade e tocam, seguram e arrastam como o usuário. Rodam na nuvem a cada push que mexe em `src/`, `tests/`, nos módulos QML ou no `cmake/owl.cmake` (workflow `Tests`); no celular, a partir de `tests/`: `cmake --preset termux && cmake --build --preset termux && ctest --preset termux`. O protocolo em TypeScript tem os seus testes em `src/ts` (`npm test`). Veja [wiki: Testes](docs/wiki/Testes.md).

## Estrutura

| Pasta | O que tem |
| --- | --- |
| `src/` | O C++, por área: `core/` (arquivos de estado, log, preferências, endereços), `media/` (reprodução, miniaturas, formatos de imagem, informações do arquivo), `library/` (listas, playlists, tela inicial, banco, busca), `jobs/` (downloads, conversões, busca de tags), `connection/` (servidores, links, image boards), `storage/`, `presentation/`, `android/`, `reduce/` (o conversor para 1080p) |
| `src/ts/` | O protocolo do servidor do Image Board Helper e da ponte de debug, em TypeScript |
| `qml/ui/`, `qml/controls/`, `qml/config/` | Os módulos QML: janela e telas, barra de reprodução, tema |
| `android/` | Manifesto, Gradle e o lado em Kotlin (activity, foreground services), ícones do launcher |
| `ports/`, `triplets/` | Overlays do vcpkg: o FFmpeg próprio com mbedTLS, a libjxl e a owl |
| `cmake/` | Ajudantes do build: blocos unity, banco do clangd, endereços, formatação, lint |
| `tests/` | Os testes Qt Test |
| `codeindex/` | Um projeto C++ à parte (em andamento): o `src/` lido pelo Clang LibTooling num SQLite |
| `web/` | A interface sozinha, no navegador: o QML do app no Qt para WebAssembly, com dados inventados ([`web/README.md`](web/README.md)) |
| `buildmcp/`, `docmcp/` | Servidores MCP para agentes: estado do build e execuções na nuvem, e a documentação do código |
| `tools/` | Scripts para preparar um Termux novo (`tools/termux/`) |
| `docs/` | Wiki, specs, planos e handoffs de design |

A arquitetura em uma página: [wiki: Arquitetura](docs/wiki/Arquitetura.md). Índice de todos os arquivos: [`docs/file-index.pt-BR.md`](docs/file-index.pt-BR.md).

## Licença

BSD-3-Clause (o código do demo do Qt e o deste projeto), com estas exceções:

- `src/reduce/` (o motor do VideoReducer) é MIT.
- O FFmpeg do APK é compilado com o x264 e o x265, então é GPL-3.0-or-later; a Exiv2 (GPL-2.0-or-later) e o youtubedl-android (GPL-3.0) também vão no APK: quem o distribuir segue a GPL. Sem o x264 e o x265 (os builds fora do Android), o FFmpeg é LGPL.
- A LibRaw é linkada estaticamente sob `LGPL-2.1-only OR CDDL-1.0`: quem distribuir o APK precisa entregar junto as fontes e os objetos dela, ou seguir a CDDL.
- Os ícones são os [Phosphor Duotone](https://github.com/phosphor-icons/core), da Phosphor Icons, MIT, menos os da barra do player, os dos tipos de arquivo e os dos botões das gavetas, desenhados para o app. Icons from SVG Repo — <https://www.svgrepo.com>. Configurações → Créditos diz o mesmo, com cada biblioteca do app, a página dela no GitHub e a licença.
- Os sons da interface (`src/presentation/sounds/`) são do [Pixabay](https://pixabay.com/): `advance/`, de [juniorsoundays](https://pixabay.com/users/juniorsoundays-19205462/), `back/`, de [Arnav Geddada](https://pixabay.com/users/arnav_geddada-51302802/), e `click/`, de [DenielCZ](https://pixabay.com/users/denielcz-50993549/), sob a [licença de conteúdo do Pixabay](https://pixabay.com/service/license-summary/), que proíbe distribuí-los sozinhos.

Os textos das licenças estão em [`LICENSES/`](LICENSES).
