# O design do app

**Português** · [English](design.en.md)

As regras visuais que valem em toda tela. Leia antes de mexer na UI. As cores, o tema escuro e os ícones estão nas "Convenções de UI" do `CLAUDE.md`; o visual (vidro, profundidade, luz do canto de cima à esquerda) vem dos handoffs Vulkanic Ashes do usuário.

## Tudo em camadas, cada aba com o espaço inteiro

Regra do usuário, 2026-11-20: **"tudo em cima do outro, priorizando o espaço para cada aba ter o máximo de espaço sem achatar com outro elemento"**.

- **O conteúdo de uma aba ocupa a tela inteira.** A lista, a grade ou o vídeo vai de borda a borda e de cima a baixo. Nenhuma barra, cabeçalho, trilho ou painel toma espaço do layout dela.
- **Barras, cabeçalhos e trilhos flutuam por cima,** como camadas: vidro (`GlassSurface`, com o conteúdo de baixo como `backdrop`) e uma sombra embaixo. Nunca um item de um `ColumnLayout`/`RowLayout` que empurre ou encolha o conteúdo.
- **O conteúdo corre por baixo da camada** e só reserva, no começo da lista, o espaço dela enquanto ela aparece: `topMargin` (ou um `topInset`) igual à altura da camada × `shown`. Quando a camada some, o conteúdo sobe para o lugar dela.
- **Abrir ou fechar uma camada nunca refaz o layout do conteúdo:** as colunas, o tamanho dos quadros e a rolagem continuam os mesmos. A camada desliza (`y`) e esmaece (`opacity`); o conteúdo de baixo não muda de largura nem de altura.
- **As camadas somem quando não estão em uso** (`IdleHide`): um momento depois do último toque. Elas voltam com uma rolagem para cima ou com um puxão no topo da lista. Uma busca aberta ou um menu da camada a seguram.
- **Uma camada separa-se do que está embaixo pela sombra, não por um véu escuro.** Nada de overlay que escureça a tela inteira atrás de um painel, de uma barra ou dos controles do vídeo (AutorTodo: "na barra lateral usar uma sombra em vez de overlay escuro", "sem overlay que escurece o vídeo"). O trilho aberto da Home não escurece mais o conteúdo: a sombra dele aprofunda ao abrir (`RailShade.qml`). Os controles do vídeo: o painel flutuante (retrato e paisagem) projeta sombra no vídeo, sem véu (`ControlsSurface.qml`); a barra fixa, nos dois sentidos, mantém o véu, por escolha do usuário ("deixa o véu nos controles fixos").
- **Contas que dependem do topo da lista descontam a camada.** O lugar salvo de uma lista é o primeiro item **abaixo** dela, e um lugar restaurado fica abaixo dela, não escondido embaixo (`TileView.topSourceRow()`/`showSourceRow()`).

### Onde isso já vale

| Camada | Arquivo | O espaço reservado |
|---|---|---|
| A linha do topo da Home | `HomeScreen.qml` (`topLine`) | `listTop` → `topInset` das listas |
| O trilho (mini e aberto) | `HomeRail.qml`, a sombra em `RailShade.qml` | nenhum: flutua sobre a grade, que não se refaz |
| O cabeçalho da gaveta de arquivos (botões, lugares, busca) | `FileBrowserPanel.qml` (`headerBar`) | `headerRoom` → `topMargin` da lista |
| O cabeçalho da gaveta da playlist (botões, abas, busca) | `PlaylistInfo.qml` (`headerBar`) | `headerRoom` → `topMargin` da lista |
| As sugestões de tags sob uma barra de busca (Home, playlist, arquivos) | `TagSuggestionList.qml` (vidro de menu, `DrawMenu`) | nenhum: flutua sobre a lista enquanto a barra tem o foco |

Nas abas Downloads e Conversões da gaveta de arquivos, o cabeçalho fica sempre à mostra, e a coluna começa abaixo dele.

### Para uma camada nova

1. Ponha a camada como irmã do conteúdo, depois dele no arquivo (fica por cima), nunca dentro do layout dele.
2. Vidro: `GlassSurface { draw: DrawBar {}; backdrop: <o conteúdo> }`. O `backdrop` nunca é um ancestral da camada, senão o efeito amostra a si mesmo.
3. Sombra: `BarShadow { anchors.top: parent.bottom; shown: … }`.
4. Saída e volta: `IdleHide`, `y: -height * (1 - shown)`.
5. O conteúdo: `topMargin: <altura> * shown`, e um `TopRest { view: <a lista> }` ao lado: sem ele, a camada que volta (ou a lista que abre) cobre o primeiro item.
6. Teste pela tela (regra do projeto): o conteúdo começa sob a camada, o primeiro item fica abaixo dela, e ele sobe quando ela some. Exemplo: `tst_ui_drawer::theListRunsUnderTheHeader`.
- **O que está coberto não desenha** (o usuário, 2026-12-22: "investiga o redesenho do vídeo atrás da Home e faz otimizações"). No Qt Quick, mudar qualquer item redesenha a janela inteira, mesmo que ele esteja debaixo de outro opaco. A barra de progresso segue a posição do player, que muda dezenas de vezes por segundo: uma música sob a Home custava 8 s de CPU a cada 4 s (150 ms depois). Quem fica sob a Home recebe `covered: home.visible` e some (`VideoStage`, `PlayerControls`), e o que segue o player para quando não é visto (`PlaybackSeekControl.seen`). À vista, a barra anda de pixel em pixel. O teste é o `tst_ui_seekbar`.

## Janelas: uma árvore de classes até `Draw`

Desde 2026-11-23 (pedido do usuário: "sem mais cada janela uma classe isolada", "faz cada coisa ter uma classe … virtual até chegar na classe Draw", "as limitações do qml joga pra c++"), nenhuma janela escolhe o próprio visual. O que ela parece vem de uma classe C++ (`src/presentation/style/draw.h`, `src/presentation/style/drawwindows.h`), e o QML só desenha:

```
QObject                  (docs/class-diagram.md)
└── Draw                 (abstrata: raio, tom, sombra)
    └── DrawWindows      (abstrata: o vidro, igual para todas: transparência do slider, desfoque, alcance, saturação)
        ├── DrawModal    (abstrata: todo modal, enquanto aberto nada atrás recebe toque)
        │   ├── DrawDialog   raio 16, sombra funda, luz do topo   → AppDialog e filhos (InfoWindow, ErrorPopup…)
        │   │   ├── DrawTagWindow  o vidro do diálogo, até 324×680 dp → TagWindow
        │   │   └── DrawLogWindow  o mesmo, mais larga            → LogWindow, BridgeLogWindow
        │   ├── DrawMenu     raio 4, ash-400                      → SmoothMenu (o padrão: os menus de ordenar e de vista), o popup de velocidade, TagSuggestionList (só o vidro)
        │   └── DrawContextMenu  (abstrata: o vidro do DrawMenu, sombra mais densa, as linhas do menu de um item segurado)
        │       ├── DrawItemMenu   280 dp                         → o menu de um item segurado (ItemActions, PlaylistTabs, HomePlaylists, DownloadsView)
        │       └── DrawVideoMenu  296 dp                         → o menu do vídeo pausado (o ItemActions do UiMain) e o AspectMenu
        ├── DrawPanel    quadrado, luz do topo, brilho        → as gavetas (MediaDrawer)
        ├── DrawScreen   a tela inteira, sem sombra, brilho   → as janelas com abas (TabWindow: SettingsPanel)
        ├── DrawBar      quadrado                             → trilho, linha do topo da Home, cabeçalho das gavetas
        └── DrawControls quadrado, ou 22 flutuante            → a barra do player, sem desfoque; a SelectionBar, flutuante e com desfoque
```

- **O renderizador é um só:** `GlassSurface { draw: DrawX {} }`. Um `Popup`/`Menu` o usa como `background:`; um painel o põe por baixo do conteúdo. Nada de `RectangularShadow`, tint ou gradiente próprio numa janela.
- **O progresso do player** (o usuário, 2026-12-23: "Azul e roxo e faz deitado tambem"): a parte já tocada vai do `playedStartColor`, pelo `playedMiddleColor`, ao `playedEndColor`, o azul e o roxo dos ícones da barra. São as cores do preenchimento do `CustomSlider` (`fillStart`, `fillMiddle`, `fillEnd`); sem elas ele é cinza, como a transparência nas Configurações.
- **Todo modal é um `DrawModal`** (o usuário, 2026-12-22: "cria uma classe filha de draw, chamada modal, que ela vai ser a base para todos os modais do programa"). O `modal: true` do `Popup` não bastava: um arraste que começava numa lista dentro do modal ainda chegava ao `DragHandler` e ao `PinchHandler` de trás, porque o Qt os procura embaixo do dedo sem perguntar ao popup. Agora o popup diz ao seu `draw` que está aberto (`draw.open`), o singleton `Modals` conta, e o `UiMain` inteiro fica com `enabled: !Modals.open`. Um menu solta a tela quando começa a fechar (`DrawModal::letGo()`), não no fim da animação: o toque logo depois de escolher já é para o que está atrás. Um diálogo a segura até sumir, como o Qt faz. Um modal novo é um `AppDialog` ou um `SmoothMenu` com o `draw:` da sua espécie, nunca um `Popup` cru. Quem desenha `opacity: enabled ? …` olha a própria condição, não o `enabled`, que também cai quando um modal abre. O teste é o `tst_ui_modal`.
- **O vidro de um modal parado não se redesenha** (2026-12-22): aberto, o desfoque fica como está (`GlassSurface.still`), em vez de ser refeito a cada quadro; uma mudança de tamanho o refaz por 300 ms. O texto das listas longas (log, info, tags) usa `Text.NativeRendering`: desenhado como curva (`DrawText`), 20 linhas levavam 25 ms por quadro, contra 1 ms (medido no PC, por software).
- **"Virtual" é C++:** cada tipo sobrescreve as funções virtuais de `Draw`/`DrawWindows`. No QML não se sobrescreve função (a categoria compiler do qmllint ficaria suja), e um `Popup` não pode herdar de um `Item`. Por isso a árvore é C++. Classes QObject não podem ser templates (o moc não as lê).
- **A transparência é uma só:** `Preferences::glassTransparency` (de 0 a 0,8, passo 0,05, padrão 0,2), o slider de Configurações → Aparência.
- **As duas gavetas são filhas do `MediaDrawer.qml`** (pedido do usuário: "faz as duas gavetas serem filhas da mesma classe garantindo consistência"): a moldura, o vidro, o cabeçalho que se esconde e a área da lista estão nele; `PlaylistInfo` e `FileBrowserPanel` só dão `headerItems` e `body` (e a de arquivos, `fromLeft`, `bodyTop`, `headerKept`).
- **Toda cor que muda com o tema notifica:** uma propriedade `CONSTANT` o QML lê uma vez só. Até 2026-11-24, `baseColor`, `lightColor`, `edgeColor` e `depthColor` eram `CONSTANT` e não acompanhavam uma troca de tema com o app aberto; o `tst_draw` (`whatTheThemeChangesNotifies`) agora reprova qualquer propriedade que muda entre os temas sem `NOTIFY`. O brilho do topo (`glowStart`, `glowEnd`, `glowWidth`; 0 = nenhum) é do `DrawWindows`, e cada janela o desenha por cima das próprias camadas.
- O popup de velocidade (`MediaControls`) é modal como os outros (um `DrawMenu`), mas ainda desenha o próprio fundo: o `GlassSurface` mora no módulo `Ui`, que importa o `MediaControls`, não o contrário.

### As estatísticas sobre o vídeo (`DrawStats`)

A demo do OpenGL ES (2026-12-25, `CubeWindow.qml`) é um `AppDialog` do tamanho da janela, sem o vidro: o fundo é o lugar do HDRI, desfocado. O X e o botão de dia e noite são brancos sobre ela nos dois temas, como os do player.

O painel de estatísticas (2026-12-24) não é um modal: o vídeo continua embaixo, e um toque nele é do vídeo; só o X é dele. Por isso é filho do `DrawControls` (o tom do player, escuro nos dois temas), com o fundo sempre no tom opaco: texto pequeno sobre um vídeo que se mexe, sem desfoque, não se lê num vidro claro. O fundo e o gráfico são um shader GLES só (`FrameGraph`), com a luz da lâmpada no canto direito. Uma barra que passou do tempo fica mais alta e vermelha: nunca só a cor.

## Textos: `DrawText`, filha de `Draw`

Desde 2026-11-29 (pedidos do usuário: "crie uma classe text filha de draw contendo vários métodos de formatação como bold, italic, font, size, color, opacity, shadow, transparency, sublinhado, marcado, hyperlink e outras", "no qml só passa a variável que vem de uma classe de armazenamento de texto constexpr", "cria uma versão claro", "ou só redesenha o text"), o estilo de um texto vem de uma árvore C++ (`src/presentation/style/drawtext.h`) e os números dela de uma classe só de `constexpr` (`src/presentation/style/textvalues.h`):

```
QObject
└── Draw
    └── DrawText           (abstrata: fonte, cor, estados, transparência, opacidade, sombra, sublinhado, tachado, marca-texto, cor dos links)
        ├── DisplayText          22 médio      o título da Home
        ├── PromptText           24            o "Click here" do player vazio
        ├── TitleText            18            o título de um diálogo, popup ou janela
        ├── HeadingText          18 negrito    o título de um painel (Info, Playlists, Rename)
        ├── NameText             16            o nome de uma linha (pasta, playlist), um campo
        ├── StrongNameText       16 negrito    a playlist acima da lista dela
        ├── BodyText             15            uma configuração, uma opção, um valor, um campo
        ├── HintText             15 cinza      o que está vazio, uma explicação
        ├── SubheadText          15 negrito, o destaque: os blocos do Info
        ├── ButtonText           15 médio      o botão de um diálogo
        ├── SmallText            14            o nome de uma linha compacta, uma opção
        ├── SecondaryText        14 cinza      a segunda linha, "Copied"
        ├── ActionText           14 médio      "Copy all"
        ├── DetailText           13 cinza      a linha embaixo de um nome (a contagem)
        ├── ChipText             13 médio      um chip, um lugar, os nomes do trilho
        ├── TabText              13 médio, MAIÚSCULAS: a aba de uma playlist
        ├── LabelText            13 médio, MAIÚSCULAS, espaçado, cinza: seção, aba
        ├── MonoText             13 monoespaçada: o token
        ├── CaptionText          12 cinza      um detalhe, um subtítulo, uma contagem
        ├── FigureText           12 cinza, algarismos tabulares: uma duração na lista
        ├── NewBadgeText         10 negrito, espaçado, a cor do fundo: NEW
        ├── LinkText             15 a cor de link, sublinhado
        ├── MarkedText           15 com marca-texto atrás ("marcado")
        │   sobre uma imagem, o vídeo ou uma pílula escura: branco nos dois temas
        ├── BadgeText            11 com sombra
        ├── PictureText          15 o nome de um tile, a velocidade
        ├── SmallPictureText     13 o nome de um tile pequeno
        ├── ToastText            14 o toast
        ├── ClockText            14 negrito    os tempos, a bolha do seek
        ├── SmallClockText       13 negrito    os tempos da barra compacta
        ├── TagText              12 médio      o chip de um tile
        ├── PictureCaptionText   12 apagado    o detalhe de um download
        ├── DurationText         11            a duração de uma miniatura
        ├── CoverCountText       16 negrito    a contagem na capa de uma playlist
        ├── GestureText          22 negrito    o valor de um gesto, o reinício
        ├── CountText             9 negrito    a contagem de uma aba (no violeta)
        └── SmallCountText        8 negrito    a contagem do trilho
```

- **Os números são `constexpr`, as cores não podem ser:** o `QColor` não é `constexpr`, então cada estilo (`TextStyle`) guarda o papel da paleta (`Colors::Color`), e a tabela dá a metade dele: `TextValues::kDark` usa a metade escura, `TextValues::kLight` (a versão clara: a escura com os links no índigo, o marca-texto na névoa e a sombra do selo reforçada) usa a clara. Um texto sobre imagem (`overPicture`) usa a metade escura nos dois temas, como o overlay.
- **A troca de tema só redesenha o texto**, sem reiniciar o app: as classes avisam `styleChanged` com o tema e com o esquema do sistema, como as janelas, e os bindings do QML leem a outra tabela.
- **No QML só se passa a variável:** `DrawnText { look: BodyText; text: … }` (`qml/ui/widgets/DrawnText.qml`: a fonte, a cor, a opacidade, a cor dos links, o marca-texto atrás das letras e a sombra) ou, num `Text`/`Label` existente, `font: BodyText.font; color: BodyText.color`. Os tipos são singletons do QML: não guardam estado, e um texto mora em cada delegate de uma lista.
- **Os textos do app são estes tipos** (desde 2026-11-29, a migração dos 124 textos que o QML escrevia à mão): cada tipo é uma combinação que o QML usava (tamanho, peso, maiúsculas, espaçamento, família, algarismos, cor e se fica sobre imagem), conferida texto por texto contra o QML de antes, então nada mudou na tela. Por isso os tipos são muitos e alguns quase iguais (títulos de 18 normais e negrito, erros em 12, 13, 14 e 18): unificar é uma mudança visível, que fica para o usuário decidir. Ficaram de fora seis: os menus cujo tamanho já vem do C++ (`AspectMenu`, três do `ItemActions`: `root.look.textSize`) e o nome do `HomeTile` (o `nameSize` dele também faz a altura do tile).
- **A fonte de um tipo só diz o que o estilo muda** (o resto fica sem resolver no `QFont`), como as linhas `font.pixelSize:` diziam: um `Label` resolve o resto onde está, então o nome dentro de um botão do Material continua com o peso médio do botão; um `Text` pega o do app.
- **Estados, as mesmas letras noutra cor:** `strongColor` (o que está escolhido ou atual, a tinta), `quietColor` (cinza), `dimColor` (o que não está escolhido), `errorColor` e `highlightColor`, cada um na metade do tema, ou na escura sobre uma imagem: `color: root.current ? SmallText.color : SmallText.dimColor`. Assim um texto que muda de cor não dobra o número de tipos.
- **Transparência e opacidade:** a transparência é das letras (o alfa da cor); a opacidade é do texto inteiro (`Item.opacity`, sombra e marca-texto juntos).
- **"Marcado" é um marca-texto:** um retângulo atrás das letras, com os cantos do `radius` da `Draw` (o `StyledText` não tem cor de fundo).
- **Os pedaços formatados** (`inBold`, `inItalic`, `inUnderline`, `inStrikeout`, `inColor`, `inLink`) montam `StyledText` e escapam o texto deles (o nome de um arquivo nunca é markup), então ficam lado a lado, nunca um dentro do outro. O `DrawnText` é texto puro por padrão; um texto feito de pedaços diz `textFormat: Text.StyledText`, e um toque num link o abre fora do app.
- **A sombra** é a da `Draw` (para longe da lâmpada, como toda sombra), desenhada por um `MultiEffect`: só nos textos sobre imagem (`BadgeText`), porque custa caro em cada delegate.
- **Todo texto é vetorial** (escolha do usuário, 2026-11-29: "texto vetorial sem perda … sem pixels truetype", "CurveRendering"): as curvas do TrueType desenhadas direto na GPU (`Text.CurveRendering`, do Qt 6.7), nítidas em qualquer tamanho e zoom, sem atlas de glifos (o Dear ImGui rasteriza o TrueType num atlas de pixels; o padrão do Qt, `QtRendering`, é um distance field, com artefatos em tamanhos grandes). O `main.cpp` põe as curvas como padrão da janela antes do QML (`DrawText::drawEveryTextAsCurves()`), o que pega também os textos que nenhum tipo desenha (os sete de fora, os sem tamanho próprio); o campo `vector` de cada estilo da `TextValues` (ligado em todos) desliga um tipo só, voltando ao distance field, se as letras pequenas dele ficarem piores como curvas.

## Movimento: a classe `Animations`

Desde 2026-11-24 (pedido do usuário: "cria a classe animations", "deixa as animações mais para o lado do cpp e o qml só reproduz", "porque quando você digita um valor fixo no qml fica super difícil achar depois"), nenhum número de movimento fica escrito no QML. Os números moram numa árvore de classes C++ (`src/presentation/style/animations.h`), como a do `Draw`: a duração e a curva de entrada e de saída, quanto tempo a coisa fica antes de sair sozinha (`waitDuration`), quanto gira (`turn`) e quantas vezes repete (`loops`). O QML só reproduz: as animações do Qt (`NumberAnimation`, `ColorAnimation`, `Behavior`) continuam tocando no ritmo da tela, mas cada valor vem da classe.

```
QObject
└── Animations            (abstrata: tempos e curvas; linear por padrão)
    ├── SlideAnim             (abstrata: entra desacelerando, sai acelerando)
    │   ├── WindowSlideAnim   250 ms             → as gavetas (PlaylistInfo, FileBrowserPanel)
    │   └── BarAnim           220 ms, some 1 s   → o cabeçalho das listas (IdleHide)
    │       └── RailAnim      dobra 2 s, some 5 s → o trilho da Home
    ├── ControlsAnim          1 s, some 3 s      → os controles sobre o vídeo (Config.controlsAnim)
    ├── IconAnim              150 ms, gira 180°  → o interruptor, a seta do SettingsChoice
    ├── FadeAnim              200 ms, fica 1,5 s → os avisos "Copiado"/"Pronto"
    ├── SpinAnim              900 ms, 360°, sem fim → o girador de pasta carregando
    ├── ScrollAnim            350 ms             → voltar ao topo (ScrollTop)
    ├── TabAnim               160 ms             → a aba aberta: o brilho e a cor chegam (TextTabs, PlaylistTabs)
    ├── NoticeAnim            (abstrata: aparece na hora, some sozinha)
    │   ├── ErrorNoticeAnim   fica 5 s           → o popup de erro (ErrorPopup)
    │   ├── ToastAnim         2,6 a 3,2 s        → o Toast, pelo tamanho do texto (waitFor)
    │   ├── ReturnOfferAnim   fica 6 s           → o voltar depois do scrub numa miniatura (ReturnButton)
    │   └── RestartOfferAnim  fica 4 s           → voltar ao começo de uma entrada retomada (RestartButton)
    ├── GestureAnim           os gestos sobre o vídeo (VideoGestures): 2× em 400 ms, segundo
    │                         toque em 300, toque abaixo de 250, scrub depois de 250,
    │                         swipe abaixo de 600, o selo por 700
    ├── RubAnim               segura 200 ms      → a prévia de uma miniatura (SceneThumbnail)
    └── PaceAnim              (abstrata: junta eventos rápidos num só; nada se move)
        ├── SearchPaceAnim    150 ms             → a busca da Home, quando a digitação para
        ├── ScrubPaceAnim     150 ms             → o arrasto no vídeo: um seek no máximo a cada
        └── ThumbCheckPaceAnim 200 ms            → a miniatura carregando confere se está na tela
```

- **Como o QML usa:** `readonly property XAnim anim: XAnim {}` dentro da animação ou do componente, e `duration: anim.duration`, `easing: anim.enterCurve`. Quando a direção importa, `anim.durationFor(entrando)` e `anim.curveFor(entrando)`: abrir, mostrar e chegar são "entrando".
- **O `MediaControls` não enxerga os tipos do app:** o `Config` guarda o `ControlsAnim` e repassa os valores dele como valores simples (`Config.controlsDuration`, `controlsEnterCurve`, …; `int` e `easingCurve`), como faz com as cores. Um `ControlsAnim` lido direto de lá dava "tipo não resolvido" no qmllint. Uma instância só serve à barra e à seek bar, que se movem juntas.
- **Um movimento novo:** uma classe nova na árvore (ou um valor novo numa que já existe), um teste no `tst_animations`, e o QML lendo dela. Nada de `duration: 300` no QML.
- **As esperas também** (pedido do usuário, 2026-11-24: "pode levar as esperas pra classe animations"): o que aparece e some sozinho é um `NoticeAnim`, e os tempos dos gestos são o `GestureAnim` (os mesmos do `installVideoGestures` do Image Board Helper). O segurar que abre o menu de um vídeo pausado é configuração do usuário (`Preferences::holdSeconds`) e continua lá. As distâncias dos gestos (10, 20, 60 e 90 px) não são tempo e ficam no `VideoGestures`.
- **Os atrasos de agrupamento também** (pedido do usuário, 2026-11-24: "pode levar os atrasos de agrupamento também"): são um `PaceAnim`. Com eles, nenhum tempo fica escrito no QML; o que sobra de número nos gestos e nas listas é distância (px), não tempo.

## Cores: a classe `Colors` e o modo claro

Desde 2026-11-23 (pedidos do usuário: "cria a classe colors que já armazena a paleta do app e do estilo vkashes", "cria um modo claro", "coloca menos cores, só as listadas na paleta do vkashes", "põe as cores dentro de um enum", "troca o white de fundo por clearglass", "e cria o darkglass com a mesma lógica"), toda cor do app é uma das 45 do enum `Colors::Color` (`src/presentation/style/colors.{h,cpp}`), transcritas da prancheta "Paleta" de https://claude.ai/artifact/DNCjt3whAMbhijz7EWqdQn: a rampa ash (9), os tons Vulkan (8), os dois vidros (`ClearGlass`, `DarkGlass`) e os 26 papéis do app. Uma tabela guarda a metade escura e a clara de cada uma; `Colors::of(Colors::X)` dá a do tema em uso.

- **O tema** é `Preferences::theme` (Escuro, Claro, Como o sistema, Vice City, Monocromático; Configurações → Aparência → Tema). `Colors::lightTheme()` o lê a cada consulta, então o C++ (a árvore `Draw`) e o QML veem sempre o mesmo.
- **Vice City e Monocromático** (o usuário, 2026-12-23: "Deixa como um tema", "tambem um tema monocromatico preto e branco e cinza") são o tema escuro com uma tabela curta de cores próprias (`kNeon`, `kGreys` em `colors.cpp`); o resto vem da metade escura. Vice City troca a parte tocada e os fios de luz (`playedXColor`, `glowXColor`) por azul, roxo e rosa, e eles brilham em volta (`Colors.neon`). Monocromático deixa em cinza tudo o que tem cor, menos erros e avisos, inclusive os dois tons dos ícones (`iconEdgeColor`, `iconFillColor`). Um tema novo é outra tabela dessas. O fundo continua o cinza-escuro do app, nunca preto puro.
- **O fio de luz** do topo de uma janela é o `EdgeGlow { draw: … }`, um só para a barra do player, as gavetas e as Configurações.
- **O QML lê** `Colors.<papel>` (o singleton) ou `Config.<papel>`, que só repassa nomes da paleta; `Config.activeTheme` segue o tema (o `Material.theme`). Nenhuma cor nova no QML: um toque é `currentLineColor`/`pressedColor`, uma borda `ash500`, um nome esmaecido `secondaryTextColor`.
- **O vidro é um material da paleta:** as janelas têm `DarkGlass` no escuro e `ClearGlass` no claro (nunca branco opaco), cada um com alfa próprio (0,85); o slider de transparência multiplica por cima. Com o vidro desligado, o tom sem o alfa.
- **Sombras:** `Config.shadowColor` (ash-50 no escuro, navy no claro) com o alfa vezes `Config.shadowStrength` (1 no escuro, ¼ no claro).
- **O que vai sobre uma miniatura** (o usuário, 2026-12-24: "Coloca só um SVG de vídeo, ou representando uma imagem, ou o SVG de GIF só"; "a resolução na miniatura você coloca no canto inferior direito"; "era para ser só a forma do quadrado"): em cima, à esquerda, o quadradinho só com o contorno e o desenho do tipo (`KindBadge`, `icons/kinds/`), os dois sem fundo; embaixo, à direita, a resolução sem caixa e a duração na dela; em cima, à direita, o ⋮. A sombra de cada um é uma cópia escura ou um contorno, nunca um efeito na GPU: uma grade tem dezenas.
- **Ficam escuros nos dois temas:** o player, o que fica sobre imagens (fichas, faixas de nome, toasts) e os véus; ali o branco continua branco. Um texto esmaecido sobre eles lê a metade escura, qualquer que seja o tema: `Colors.dark(Colors.DimTextColor)` (a faixa do nome do `MediaTile`).
- **Os ícones** (pedido do usuário, 2026-11-24: "deixa os svgs pretos no tema claro"): os SVGs soltos de `qml/ui/icons/` são brancos; o `Icon` (e o `HeaderButton` e o `CircleButton`, que o usam) tem por padrão `tint: Config.iconTint`, transparente no escuro (o branco do SVG) e `#09102b` no claro, o navy da tinta, que é o "preto" da paleta. Um ícone sobre o player ou sobre o overlay de uma imagem diz `tint: "transparent"` (o `TopCorner`, o `ReturnButton`, a contagem do `HomePlaylists`). O `tst_ui_lighttheme` confere o texto e os ícones nos dois temas.
- **O tema pinta os ícones** (o usuário, 2026-12-23: "faz a troca de cor dos ícones agora"): cada ícone é um arquivo só, desenhado em branco ou no azul e roxo do player (`#21A1DE`, `#5B2067`). O `Icons` (C++, `icons.cpp`) lê o SVG, põe as cores do tema no lugar dessas duas (ou uma tinta só em tudo) e o Qt o desenha; o endereço é `image://icon/<cores>/<arquivo>`, e um tema novo repinta sozinho. No QML, só `Config.paintIcon(source, ink)`, que o `Icon`, o `BarButton` e o `FileIcon` já chamam. Não há mais variantes `_Dark.svg` nem efeito na GPU. Um tema dá as suas cores aos ícones com duas linhas na tabela dele (`IconEdgeColor`, `IconFillColor`). Conferem: `tst_icons` e `tst_ui_fileicons`.
- **Os ícones são do Phosphor Duotone** (o usuário, 2026-12-23: "Usa o Phosphor Duotone Icons"; MIT, pelo SVG Repo): um ícone novo vem do mesmo pacote, com `width`/`height` 24, `fill="#FFFFFF"` e o comentário de crédito dos outros; o segundo tom é a opacidade do próprio SVG, que a tinta do tema mantém. Ficam os desenhos do usuário: a barra do player (`icons/bar/`), os tipos de arquivo (`icons/types/`), `file_drawer.svg` e `playlist.svg`. O crédito e a licença estão em Configurações → Créditos (`Credits`, C++).
- **Info, Sair e os Créditos** (o usuário, 2026-12-23: "Falta um botão de info na barra, creditos pra todo mundo e botao sair que encerra o app", "Info é mais a parte tecnica", "Os creditos ficam nas config"): a barra da Home termina em Info e Sair. O Info é a janela de informações sem arquivo (`InfoWindow` com `alone`), com as seções do `AppInfo` (C++): o app, o celular, o sistema, a GPU, os decodificadores e a versão de cada biblioteca. O Sair é o comando `quit` (`closeApp()`, o mesmo do Fechar da notificação) e só pergunta com um download ou uma conversão em andamento. Os Créditos têm todos: as bibliotecas saem do vcpkg no configure (`cmake/credits.cmake`: nome, versão, licença, GitHub e o texto dos autores), e o resto é uma linha em `credits.cpp`, com os donos das ferramentas, linguagens e marcas (`Credits::owners()`). No fim, o aviso do autor sobre a IA. Conferem: `tst_appinfo`, `tst_ui_appinfo` e `tst_ui_credits`.
- **Cada pasta tem o ícone do que guarda** (o usuário, 2026-12-23: "cada pasta você pega um SVG que representa ela"): o `FolderIcons` (C++) o escolhe pelas palavras do nome, sem acento nem maiúscula, em inglês e português; o que os arquivos são vem antes do app de origem ("WhatsApp Video" é um filme). Uma palavra nova é uma linha em `kWordIcons`, e um ícone novo um arquivo em `icons/folders/`. Sem palavra conhecida, a pasta comum. Conferem: `tst_foldericons` e `tst_ui_foldericons`.
- **Nenhum emoji nem símbolo como texto na interface** (pedido do usuário, 2026-11-24: "identifica todos os emojis usados na UI e os substitui por SVG", "pra deixar o app bem mais limpo e elegante"): ✕, ▶, ⏸, ↺, ✓, +, 🕘, 🌐, 📱 e ≡ são SVGs de `qml/ui/icons/` (brancos, do Phosphor Duotone como os outros), mostrados pelo `Icon`. Os tiles e as linhas dizem `actionIcon` (o nome do ícone), não `actionText`; o selo sobre o vídeo é `VideoGestures.showIcon()`. O `tst_ui_icons` lê o QML do app nos recursos e reprova um emoji novo. Ficam como texto os números ("1.0x", "−10 s", o "×" das dimensões).

## Abas: a classe-mãe `Tabs`

Desde 2026-11-24 (pedido do usuário: "faz a janela própria de configurações com abas e cria a classe mãe tabs para todas as abas"; desenho nas pranchetas "Configurações" e "Barra de abas universal" de https://claude.ai/artifact/DNCjt3whAMbhijz7EWqdQn), o estado de toda barra de abas é de uma classe C++, `Tabs` (`src/presentation/ui/tabs.{h,cpp}`): `current` (a chave da aba aberta), `currentIndex`, `entries` (`tabEntry`: chave, título em `tr()`, ícone, contagem), `first` (para onde o Voltar volta) e `tap(key)`, que abre outra aba ou, na aba já aberta, emite `reselected` (a lista volta ao topo). Nenhuma barra guarda a própria aba. Um tipo só diz as suas abas (`entriesNow()`) e chama `refresh()` quando elas mudam; numa troca de idioma (`QEvent::LanguageChange`), os títulos são refeitos.

- **`SettingsTabs`:** as dez seções das configurações; `conversions: false` (sem MediaCodec) tira Conversões, e se ela estava aberta, a primeira abre.
- **`TabWindow.qml`:** uma janela própria que ocupa a tela (`DrawScreen`), com cabeçalho (← e título), a barra `TextTabs` e a página da aba aberta, que rola. As páginas são filhas dela, cada uma `visible` enquanto a aba dela está aberta; outra aba, ou um toque na aberta, começa do topo. O ← emite `backTapped`, que o `UiMain` liga ao Voltar. O `SettingsPanel` é uma `TabWindow`, e o `BackStack` guarda a aba dele e a reabre.
- **`TextTabs.qml`:** a barra de abas de texto (títulos em maiúsculas; a aberta na tinta, sobre o brilho de 2 dp do índigo ao violeta; as outras em `secondaryTextColor`; um toque em `currentLineColor`). Desliza de lado quando as abas não cabem, mantendo a aberta à vista.
- **`FileTabs` e `IconTabs.qml`:** as abas da gaveta de arquivos (Arquivos, Downloads, Conversões) como ícones no cabeçalho; o `IconTabs` é um `Repeater` de `HeaderButton`, cujos botões entram direto no `RowLayout` do cabeçalho e estreitam com os outros. A aberta fica acesa e na tinta, e o que está em andamento conta num selo violeta (`badgeColor`, texto branco nos dois temas; `downloadCount`/`conversionCount`). O `tab` do `FileBrowserPanel` agora é a chave (`"files"`, `"downloads"`, `"conversions"`), não um número.
- **`HomeTabs`:** Para você, Pastas, Playlists, as três primeiras linhas do trilho (`HomeRail`, um `Repeater` sobre as `entries`); um toque numa delas vai ao `Tabs.tap()`, e o `chosen` fica para as ações (busca, player, gavetas, link, configurações). O `tab` do `HomeScreen` só lê o `current`; a aba de novo sai da pasta ou volta ao topo (`reselected`). O selo do trilho também é o violeta.
- **`MediaLists` é um `Tabs`:** as fichas da gaveta da playlist (Histórico, Online, Dispositivo, com os ícones `history`, `globe` e `smartphone`, e uma aba por playlist, com nome e contagem, refeitas a cada mudança da biblioteca); `current` é a aba mostrada (`shownTab`/`showTab()` continuam, pelo nome que o app conhecia), e um toque (`tap`) numa ficha mostra a lista ou, na já mostrada, emite `reselected`. As fichas das playlists ainda se desenham do model da biblioteca (o arrastar, o segurar, o "tocando agora"). Como fechar uma playlist antes da mostrada remove a linha antes de avisar o índice novo, o `MediaLists` responde `whenMissing() = Keep`: a aba nunca passa pelo Histórico no caminho.
- **Hoje toda barra de abas passa pelo `Tabs`:** as configurações, a gaveta de arquivos, o trilho da Home e as fichas da playlist. O `setCurrent` e o `whenMissing` são virtuais: o tipo que tem mais a fazer quando uma aba abre (o `MediaLists`: salvar, mostrar na biblioteca) o faz ali.
## O ícone do launcher

Desde 2026-11-24 o ícone é próprio (o pedido do usuário: "um quadrado em perspectiva e vários painéis atrás, para mostrar o app de painéis um em cima do outro"). São três painéis de vidro fosco bem juntos, como as camadas do app. O da frente é cinza (ash) e leva o ▶; os de trás são vermelhos, de rosa a carmim (o tom do `errorColor`; o usuário escolheu o vermelho para o app depois de vê-lo no debug). A luz vem de cima à direita (os diagramas do usuário): as bordas de cima e da direita acendem, o canto de cima à direita reflete, o lado esquerdo escurece, e a pilha faz sombra no chão, para baixo e à esquerda. O desenho foi feito na prancheta "Logo" do canvas de design.

- **Vidro arranhado:** cada painel tem riscos finos (o pedido do usuário: "um pouquinho arranhada para parecer vidro mesmo"), a maioria na mesma direção, como de um pano passado, e alguns soltos. Eles clareiam do lado da luz. É o mesmo desenho virado de outro jeito em cada painel, com a força em `scratch` no script.
- **Por que PNG:** o vidro precisa de desfoque, grão e riscos, que um vector drawable não tem. A camada da frente é um PNG por densidade (108 dp: de 108 a 432 px), gerado de `android/launcher/foreground.svg.in` pelo `android/launcher/make_icons.py` (rsvg-convert). O fundo é a cor `#131313`, a mesma em que o vidro foi desenhado: o fosco de cada painel é pintado nela, então as duas precisam ser iguais.
- **Escala:** o launcher mostra só os 72 dp do meio e recorta num círculo de uns 66. O `SCALE` (0.78) deixa os cantos da pilha dentro desse círculo.
- **Um ícone por pacote:** no `.debug` o quadrado da frente também é vermelho, todo ele; o `.reldebug` (o `.relDbg` até o OwlView) é o do app em verde. O ▶ e o formato são os mesmos nos três, para continuarem sendo o mesmo app. As cores ficam no `PACKAGES` do script, e os PNGs vão para `res-debug/` e `res-reldbg/`. Como os dois são o build type `debug` do Gradle, o CMake escreve qual pasta usar (`debugRes` no `qtmediaplayer.properties`).
- **Ícones temáticos (Android 13+):** a camada monocromática (`monochrome.svg.in`) é a silhueta: a frente cheia com o ▶ vazado e as bordas dos dois de trás. Ela é igual nos três pacotes, porque o launcher só usa o alfa e pinta com a cor do tema.
- **Mudou uma cor ou um SVG:** rode `python3 android/launcher/make_icons.py` e faça o commit dos PNGs.

## Sombras

- **Sempre suaves:** a `RectangularShadow` (`QtQuick.Effects`), cujo falloff o shader calcula, e não gradientes com paradas, que mostram degraus no tom escuro (o usuário, 2026-11-20: "suaviza as sombras, estão com um aspecto de escada").
- A sombra de uma barra é a `BarShadow`, que tem um teste de pixels em `tst_ui_glass` (cada linha um pouco mais clara que a de cima).
- A sombra sai junto com a camada dela (`shown`) e nunca fica para trás.
- Nunca preto puro: a cor das sombras parte de `Config.depthColor`.
