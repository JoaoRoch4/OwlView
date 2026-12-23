# Arquitetura

**Português** · [English](Arquitetura-en.md)

**A regra:** o QML é só interface e entrada e saída. Tudo que decide alguma coisa (o que toca em seguida, salvar e restaurar, posições, orientação, miniaturas, ordenação, layout) fica em C++, exposto ao QML como models, propriedades, invokables e sinais. A exceção é o protocolo do servidor do Image Board Helper, escrito em TypeScript (`src/ts/`) e rodado num `QJSEngine` próprio.

```
Main.qml (só a janela) → UiMain.qml (o hub: o único MediaPlayer + VideoOutput, a barra, as gavetas, a tela inicial)
  ├─ PlaylistLibrary → PlaylistModel        várias playlists / uma playlist
  ├─ HistoryList, OnlineList, SnapshotQueue    as outras listas
  ├─ MediaLists                             liga as listas entre si
  ├─ PlayerSession ← PlayQueue              toca uma fila; retomada pelo PositionBook,
  │                                         links pelo LinkResolver (yt-dlp), orientação
  ├─ StateFile                              todo estado salvo (MessagePack), gravado fora da thread da GUI
  ├─ ThumbService                           miniaturas WebP, image://thumb/<base64url>
  ├─ TileLayout / HomeFeed / HomeStream / MasonryLayout   layouts das listas
  ├─ MediaIndex / FileBrowser               varredura do armazenamento, listagem de pastas
  ├─ DownloadManager / ReduceManager        downloads (yt-dlp), conversão para 1080p
  ├─ ScriptBridge + BridgeServer (+ src/ts) HTTP num 127.x.y.z:porta sorteado, em threads próprias, para o userscript
  ├─ MediaDb / SearchService / TagBrowser   o banco SQLite (FTS5), a busca e as tags
  └─ DebugBridge                            rotas /debug/*, só nos apps depuráveis
```

## A árvore das classes

O app não tem raiz própria desde a 0.0.11 (decisão do usuário de 2026-12-01: saíram o `AppBase` e o `QtObj`, as raízes da 0.0.93). Uma classe com sinais, propriedades ou QML herda direto do `QObject` ou de outra base do Qt (`QAbstractListModel`, `QImageIOHandler`…); uma de C++ puro não tem base.

```
QObject
├─ Draw
│  ├─ DrawWindows   o vidro das janelas, menus, gavetas, barras
│  ├─ DrawText      os 36 estilos de texto (BodyText, ClockText…)
│  └─ Lamp          a luz e as sombras
├─ Animations       tempos e curvas de cada movimento
└─ Tabs, Info, PlayerSession, Preferences, ThumbService…

Render, StaticValues, TextValues, MediaDb, FrameGrabber…   (C++ puro, sem base)
```

O diagrama inteiro, por área, está em `docs/class-diagram.md` (o GitHub o desenha), que também é a página inicial da documentação do Doxygen (`native maestro B -d`).

## Módulos QML

| Módulo | Conteúdo |
| --- | --- |
| `qml/ui/` (módulo `Ui`) | Em pastas por papel (`app`, `home`, `player`, `drawers`, `settings`, `windows`, `widgets`, `look`): a janela (`Main.qml`), o que vai nela (`UiMain.qml` e as partes dele: `VideoStage`, `PlayerControls`, `EdgePulls`…), a tela inicial (`Home*.qml`), as gavetas, menus, diálogos, as Configurações |
| `qml/controls/` (`MediaControls`) | A barra de reprodução: transporte, busca, volume, velocidade |
| `qml/config/` (`Config`) | O tema: cores, tamanhos, ícones (`Config.iconName()` escolhe `X.svg` ou `X_Dark.svg`) |

Os tipos C++ ficam no módulo do executável, `io.qt.filenameprovider` (o nome herdado do demo). Arquivo QML ou ícone novo entra no `CMakeLists.txt` do módulo dele.

## As listas

Cada lista tem seu código e seu arquivo:

- `PlaylistLibrary` (`playlists.bin`) guarda as playlists; cada uma é um `PlaylistModel` com as entradas, o item atual, a ordem do aleatório e a repetição.
- `HistoryList` (`history.bin`): o que tocou, o mais novo em cima.
- `OnlineList` (`online.bin`): os links vistos.
- `SnapshotQueue` (`queue.bin`): uma cópia congelada da lista de onde se tocou.
- `DeviceList`: as mídias do aparelho, na aba Dispositivo.

Elas só compartilham as interfaces `MediaList` (o que a gaveta mostra) e `PlayQueue` (o que o player toca). O `MediaLists` é o único que conhece todas: registra o que tocou, leva renomeações e remoções a todas e guarda a fila.

## Reprodução

O `PlayerSession` toca uma fila no `MediaPlayer`: carrega e retoma (o seek só depois de `LoadedMedia`, porque o backend FFmpeg do Qt 6.12 descarta seeks anteriores), mostra imagens no lugar do vídeo, resolve links pelo yt-dlp, gira a tela pelo formato do vídeo, mantém a tela ligada, pergunta pelos vídeos pesados e alimenta a notificação de mídia. As posições ficam no `PositionBook` (`positions.bin`).

## O botão Voltar

No Qt 6.12, um Voltar do Android que nenhum item aceita manda o app para segundo plano, e o `closing` da janela nunca chega. O Voltar chega pelas teclas, só ao item com foco e aos pais dele. Então a raiz do `UiMain` é um `BackScope`, que guarda o foco e aceita o Voltar enquanto há para onde voltar, e todo popup tem `focus: true`, para o Qt fechá-lo antes.

O que o Voltar faz é o `BackStack` (C++): o `UiMain` informa cada lugar a que chega (a tela inicial numa aba ou o player, e uma gaveta, as configurações ou o cartão de informações por cima, com a aba deles), e o Voltar reabre o anterior. A tela inicial sem nada aberto é a raiz: ali o Voltar fecha a busca, a pasta ou o trilho, e depois sai do app.

## Persistência

Toda lista salva passa pelo `StateFile`: uma marca de alterado, um snapshot na thread da GUI e a gravação numa thread própria. Desde 2026-12-12 o arquivo é `<nome>.bin`, em MessagePack pelo `owl::serial` (da stl `owl`, `cmake/owl.cmake`), gravado inteiro ou nada; o `<nome>.json` antigo é lido uma vez, enquanto não existe o `.bin`, e fica onde estava. **Nunca se grava em disco nem se faz `fsync` na thread da GUI**: isso causou ANRs. Um arquivo ilegível é guardado como `<nome>.bad`. O `QSettings` guarda só as preferências pequenas.

## Miniaturas

O `ThumbService` gera WebP a 640, 256 e 128 px em `thumbs/v4/` e guarda os fatos (formato, duração, fps) em `thumbs/v3/facts.bin`. O QML as pede como `image://thumb/<base64url>` por um provider assíncrono; uma thread decodifica, as da tela primeiro, de cima para baixo, e cancela o que saiu dela.

Segurar uma miniatura toca o vídeo nela (`ScenePreview`), e deslizar o dedo o move: do ponto onde o deslize começa, a borda direita é o fim do vídeo e a esquerda o começo (`PreviewRub`). Onde o dedo solta fica guardado: a miniatura volta dali da próxima vez que for segurada, e o vídeo aberto logo depois começa ali, com um botão para voltar à posição salva (`ScrubPlace`).

## Lado Android

O lado Android fica em `android/src/com/rocha/owlview/` (`com/example/qtmediaplayer` até 2026-12-03), todo em Kotlin desde o OwlView 0.0.1: `PlayerActivity`, os foreground services (`PlaybackService`, `DownloadService`, `ReduceService`, `BridgeService`), `TreePicker`, `HeifDecoder`, o `GalleryDl` e o `YtDlpLines` (os downloads pelo gallery-dl e pelo yt-dlp) e utilitários pequenos (`AppAccess`, `AppExit`, `AppLocale`, `FullScreen`, `RefreshRate`). O C++ chega lá pelo `QJniObject`, ou pelo `src/android/jnicall.h` quando a exceção Java importa. Os formatos de imagem além dos do Qt (`qavif`, `qjxl`, `qraw`, `qheif`) são plugins estáticos.

## Problemas conhecidos

- **Vulkan não:** os quadros do MediaCodec só chegam ao scene graph como textura GL `ExternalOES`.
- **Acessibilidade do Qt desligada:** a ponte travava a thread principal e causava ANRs na rotação. Liga com `--a11y` no extra `devArgs`.
- O Qt para Android não tem ICU: a ordem natural de nomes é o `naturalCompare()` (`owl/external/qt/core/naturalorder.h`, da owl-stl).
- Se o MediaCodec não está disponível, o FFmpeg decodifica na CPU sem avisar (o cartão Informações mostra "Software (FFmpeg)").
