# Um visualizador de imagens próprio, separado do player (2026-12-15)

## O pedido

O usuário, 2026-12-15:
- "Depois vamos fazer uma classe ImageView separada do player"
- "aquele bug de mostrar os controles do player na visualização da imagem continua, então é melhor abandonar aquele player e fazer um visualizador de imagem próprio."
- "Vai pelo visualizador próprio de ponta a ponta usando a gpu"
- "Vai pelo mosaico de texturas com o ASTC depois"
- Uma playlist tocando que chega numa imagem: "Liberar a memoria e abrir o imageview"
- "E ele tem que ter um scroll bem suave para ler quadrinhos também."

**Para quê:** ver imagens sem a cara de player (nada de barra de tempo nem play por cima de uma foto), com zoom nítido até o pixel real, e ler quadrinhos rolando liso.

## Como é hoje

- **A imagem é um vídeo de mentira dentro do player.** O `PlayerSession::load` vê que a entrada é imagem (`MediaKind::kImage`) e chama o `showImage`: para o `MediaPlayer`, guarda `image_`, se é animada, SVG ou longa e o tamanho (`imageChanged`).
- **A tela do player inteira tem de lembrar que é imagem.** O `showingImage` passa por uns 15 lugares de `UiMain.qml`, `PlayerControls.qml` e `VideoStage.qml`, cada um com a sua exceção (esconder a barra, o seek, o véu, o toque que mostra os controles). Uma exceção esquecida põe os controles por cima da foto: é o bug que continua.
- **O desenho:** `VideoStage.qml` tem um `Image` limitado aos pixels da tela, outro a 3× quando o zoom passa de 1,5, um `AnimatedImage`, o `VectorPicture` e o `ComicView` (tiras longas em faixas de 1024 px de `Image` com `sourceClipRect`). O zoom é o `PinchZoom` (até 6×), que escala o quadro do vídeo.
- **A navegação:** o próximo e o anterior são os da `PlayQueue` do player. Toda abertura passa pelo `PlayerSession` (`playFrom`, `playOutside`, `resumeQueue`, e o comando `playOutside` da ponte de debug).
- **A memória:** o `PlayerRest` solta uma imagem como solta um vídeo pausado; o `MemoryCare` devolve memória depois.

## Abordagens

1. **Um visualizador próprio, de ponta a ponta** (a escolhida: "Vai pelo visualizador próprio de ponta a ponta"). Uma classe C++ é dona da imagem e da navegação, uma tela própria a mostra, e o player deixa de saber o que é imagem.
2. **Tela nova com o estado na sessão do player.** Descartada: o `PlayerSession` continuaria sabendo de imagem, e a mistura que gera o bug ficaria pela metade.
3. **Consertar o bug dentro do player.** Descartada pelo usuário: "é melhor abandonar aquele player".

**Na GPU** (a escolhida: "Vai pelo mosaico de texturas com o ASTC depois"):
1. **Mosaico de texturas com níveis, num item próprio em C++** (escolhida): só os blocos visíveis, no nível certo, viram textura; zoom e rolagem são uma transformação.
2. **O mesmo com os blocos em ASTC 4×4:** vem depois, sobre o mesmo item (a tarefa do cache ASTC, que depende da decisão sobre a `ktx` e o caminho GLES do Qt).
3. **O `Image` do Qt Quick com mipmaps:** descartada; uma imagem enorme sobe inteira ou perde nitidez no zoom.

## O desenho

### O que o usuário vê

```
┌──────────────────────────┐
│ ←  foto_123.jpg   ⓘ ⤴ 🗑 ≣│  ← barra fina, por cima; some e volta com um toque
│                          │
│      [ a imagem, na      │  ← pinça e toque duplo: zoom até o pixel real
│        tela inteira ]    │  ← deslizar para o lado: a imagem anterior/seguinte
│                          │
│           3 / 48         │
└──────────────────────────┘
```

- **Uma tela própria** (`ImageViewer.qml`), acima da Home e do player, em tela cheia, no fundo escuro do tema (nada de preto puro).
- **A barra** (vidro, por cima, como as outras camadas): voltar, o nome, Info (a `InfoWindow` de hoje), compartilhar, apagar (pelo `FileActions`, com a confirmação de hoje) e o botão da leitura contínua (≣). Some sozinha depois de 3 s e volta com um toque. **Não há controle de player nenhum.**
- **Zoom:** pinça e toque duplo (encaixar na tela ↔ pixel real), de 1× até o pixel real e um pouco além; com zoom, um dedo arrasta a imagem, e o deslizar para o lado só troca de imagem quando a borda chegou.
- **GIF, WebP e AVIF animados:** a animação do Qt (`AnimatedImage`), fora do mosaico; um toque pausa ou continua (resolve o item do `TODO.md`), um toque fora do centro mostra a barra.
- **SVG:** o `VectorPicture` de hoje, fora do mosaico.
- **O Voltar** fecha o visualizador e volta para onde ele foi aberto (um lugar novo no `BackStack`).
- **A orientação:** a de agora; o visualizador não gira o celular sozinho.

### Navegação

- **Entre as imagens da lista de onde ela veio:** a mesma `PlayQueue` que o player usaria (a playlist, a pasta do navegador, a cópia congelada da lista). O próximo e o anterior pulam os vídeos e áudios.
- **Um vídeo no caminho:** deslizar até depois da última imagem antes de um vídeo abre esse vídeo no player normal, na posição guardada dele. *(Proposta do Claude, sem objeção: uma lista mista continua andando nos dois sentidos.)*
- **Uma playlist tocando que chega numa imagem** ("Liberar a memoria e abrir o imageview"): o player solta o vídeo (para, solta a fonte e pede ao `MemoryCare`, como no descanso) e o visualizador abre naquela imagem. Fechar o visualizador volta para o player, parado no fim do vídeo anterior.
- **O Histórico** continua recebendo a imagem vista (o `played` de hoje).
- **A ordem é a da fila:** o próximo e o anterior seguem o `nextIndex`/`previousIndex` da `PlayQueue`, então o aleatório e a repetição da playlist valem aqui também. *(Decisão do Claude.)*
- **Fechar depois de uma playlist que chegou numa imagem:** o visualizador fecha para o player, que fica sem mídia carregada (ele soltou o vídeo); um toque na playlist ou no play retoma de onde a fila está. *(Decisão do Claude: a memória já foi solta, recarregar sozinho iria contra o pedido.)*

### Leitura contínua (quadrinhos)

- **Uma tira longa** (`isLongImage`: um webtoon) abre já na largura da tela, rolando para baixo. Substitui o `ComicView`.
- **Um capítulo em várias imagens** (uma pasta, uma playlist): com o ≣ ligado, as imagens da lista ficam empilhadas num scroll vertical só, na largura da tela, sem espaço entre elas. O deslizar para o lado vai para a pasta ou o bloco anterior/seguinte só se houver; senão não faz nada. *(Proposta do Claude, aceita junto com "Pode continuar escrevendo o design".)* O ≣ fica gravado (`viewer/continuous`).
- A leitura contínua junta só as imagens paradas e não animadas; um GIF ou um SVG no meio aparece como ele é, no seu lugar.

### A rolagem suave (requisito)

"um scroll bem suave para ler quadrinhos":
- **A rolagem é só uma transformação:** a posição muda a matriz do nó da cena, na thread de render; nada é decodificado nem montado na thread da GUI.
- **O ritmo das listas do app:** `Config.flickDeceleration` e `Config.flickVelocity`.
- **Blocos antes do dedo:** os de 1 a 2 telas à frente, no sentido da rolagem, são pedidos antes (a mesma ideia do `Config.thumbScreensAhead`); os atrás ficam até 1 tela.
- **Nunca uma faixa vazia:** enquanto o bloco nítido não chega, aparece o nível mais baixo, já pronto (um pouco desfocado por um instante, nunca branco).
- **Um teto de envios por quadro:** no máximo alguns blocos sobem à GPU por quadro (o número é do construtor, medido no celular), para um bloco grande não engasgar.
- **A meta:** nenhum quadro perdido rolando uma tira de 720 × 30 000 px e um capítulo de 40 páginas no celular, na taxa da tela (`ScreenRate`). Conferido com o tempo de cada quadro (a ponte de debug ou o `QSG_RENDER_TIMING`) e com `perf` na nuvem, como no perfil de rolagem de antes.

### O mosaico na GPU

**`owl::media::images::TiledImage`** (um `QQuickItem` C++, `QML_ELEMENT`, em `src/media/images/`, pasta nova):
- **Níveis:** o nível 0 é o pixel real; cada nível tem a metade do anterior, até caber na tela. O nível desenhado é o menor que não fica abaixo dos pixels da tela no zoom atual.
- **Blocos de 512 × 512** (`kTileSize`), cada um uma textura (`QSGTexture`) num `QSGSimpleTextureNode` (ou um nó de geometria própria, se medir melhor), debaixo de um `QSGTransformNode` que leva o zoom e a rolagem.
- **Só o que está perto da tela vira textura;** os blocos que saem da faixa de antecipação são soltos (a textura apagada na thread de render).
- **A rotação EXIF** é aplicada na leitura.
- **O formato do bloco é trocável:** a decodificação entrega um `TileImage` (hoje um `QImage` RGBA/RGB, amanhã os bytes ASTC 4×4 com o tamanho), e só a criação da textura sabe qual é. O ASTC entra depois sem mexer no resto.

**`owl::media::images::TileDecoder`** (a decodificação, fora da thread da GUI):
- Numa thread própria (um `owl::async::Worker`), com fila por prioridade: os blocos na tela primeiro, os à frente depois; um pedido que saiu da faixa é cancelado.
- **Leitura por região quando o formato deixa** (`QImageReader` com `setClipRect`/`setScaledClipRect`, que o JPEG do Qt aceita); senão, o nível é decodificado uma vez já reduzido (`setScaledSize`) e cortado em blocos.
- **Na RAM, no máximo um nível inteiro de cada vez** por imagem; o nível 0 de uma imagem enorme sem leitura por região vai por faixas.
- Os formatos são os do app (os plugins `qavif`, `qjxl`, `qraw`, `qheif` incluídos): o que o `QImageReader` lê, também por `content://` no Android (o motor de arquivos do Qt).
- **Uma imagem de um link** (o Online, o Image Board Helper): baixada antes para o cache do app (uma thread, como as miniaturas) e lida de lá; enquanto chega, a miniatura dela, se houver, ocupa o lugar. *(Decisão do Claude: o `QImageReader` não lê `http`.)*

### O C++: `owl::media::images::ImageView`

O estado do visualizador, para o QML só mostrar (`QObject`, `QML_ELEMENT`, em `src/media/images/`):
- **Propriedades** (`FINAL`, tipadas): `source`, `kind` (`Still`, `Animated`, `Vector`, `Long`), `size` (com o EXIF), `index` e `count` (as imagens da fila, para o "3 / 48"), `open`, `continuous`, e o modelo da leitura contínua (as imagens da fila com o tamanho de cada uma, para o empilhamento saber as alturas sem decodificar).
- **Invokables:** `show(queue, row)`, `next()`, `previous()`, `close()`, `setContinuous(bool)`.
- **Sinais:** `videoWanted(source)` (um vídeo no caminho: o `UiMain` o entrega ao `PlayerSession`), `closed()`.
- Lê o tipo e o tamanho com o `QImageReader` fora da thread da GUI (o que o `showImage` faz hoje na thread da GUI).

### O que sai do player

- **`PlayerSession`:** sai `image`, `imageAnimated`, `imageVector`, `imageSize`, `imageLong`, `showImage`, `setImage` e `imageChanged`. No lugar, o `load` de uma imagem solta o player e emite `imageWanted(queue, row)`. O que o `PlayerRest` e a forma do vídeo (`Shape`) fazem por imagem sai junto.
- **`UiMain.qml`, `PlayerControls.qml`, `VideoStage.qml`:** sai o `showingImage` e toda exceção dele; sai o `ComicView.qml` e os `Image`/`AnimatedImage`/`VectorPicture` do `VideoStage`. O `PinchZoom` fica para o vídeo.
- **O `UiMain`** liga `session.imageWanted` → `imageView.show(...)` e `imageView.videoWanted` → `session.playFrom(...)`, e põe o `ImageViewer` na pilha de camadas.

### Memória

- **Ao sair da tela** (o app para o segundo plano, ou o visualizador fecha): as texturas e a fila de blocos são soltas, e o `MemoryCare` é chamado. Na volta, os blocos da tela são pedidos de novo.
- **Um teto de texturas** (o construtor mede; algo como 64 MB de blocos RGBA no celular), o mais longe da tela sai primeiro.

## Testes

Todo recurso com o teste da tela (regra do usuário):
- **`tst_tiledimage`:** os níveis e os blocos de uma imagem (quais blocos, em qual nível, para um zoom e uma posição); a faixa de antecipação no sentido da rolagem; o teto de memória; a rotação EXIF; a leitura por região e o corte de um nível.
- **`tst_imageview`:** `show`, `next`/`previous` pulando vídeos, o `videoWanted` no caminho, o `count`/`index`, o tipo (`Still`, `Animated`, `Vector`, `Long`), o `continuous` gravado.
- **`tst_playersession`:** uma imagem na fila emite `imageWanted` e solta o player; o player não tem mais propriedade de imagem.
- **`tst_ui_imageviewer`:** carrega o `ImageViewer.qml`, desliza para a seguinte e a anterior, pinça e toque duplo (o zoom no `TiledImage`), o toque que mostra e esconde a barra, o toque que pausa um GIF, o Voltar; e confere que **nenhum controle de player** existe na cena.
- **`tst_ui_comicscroll`:** rola uma tira longa e um capítulo empilhado com `mouseMove` e confere que nenhum bloco na tela fica sem textura (o nível baixo no lugar).
- **O X11 da nuvem** abre uma imagem e uma tira longa no tour.

## Fora deste trabalho

- **O ASTC 4×4** nos blocos (a tarefa pendente do cache ASTC; o formato trocável já o espera).
- Editar, cortar, girar a imagem.
- Apresentação de slides automática.

## O que fica com o construtor

- O número de envios de blocos por quadro e o teto de texturas, medidos no celular.
- `QSGSimpleTextureNode` por bloco ou uma geometria própria.
- O nível escolhido entre dois níveis no meio de uma pinça (arredondar para cima ou para baixo), contanto que nunca fique abaixo dos pixels da tela parado.
- Os ícones da barra (SVGs brancos, `Icon.qml`, invertidos no tema claro) e o texto traduzido no `.ts`.
- Versão: cada commit do app sobe o patch.
