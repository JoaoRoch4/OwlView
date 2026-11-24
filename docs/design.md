# O design do app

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

Nas abas Downloads e Conversões da gaveta de arquivos, o cabeçalho fica sempre à mostra, e a coluna começa abaixo dele.

### Para uma camada nova

1. Ponha a camada como irmã do conteúdo, depois dele no arquivo (fica por cima), nunca dentro do layout dele.
2. Vidro: `GlassSurface { draw: DrawBar {}; backdrop: <o conteúdo> }`. O `backdrop` nunca é um ancestral da camada, senão o efeito amostra a si mesmo.
3. Sombra: `BarShadow { anchors.top: parent.bottom; shown: … }`.
4. Saída e volta: `IdleHide`, `y: -height * (1 - shown)`.
5. O conteúdo: `topMargin: <altura> * shown`.
6. Teste pela tela (regra do projeto): o conteúdo começa sob a camada, o primeiro item fica abaixo dela, e ele sobe quando ela some. Exemplo: `tst_ui_drawer::theListRunsUnderTheHeader`.

## Janelas: uma árvore de classes até `Draw`

Desde 2026-11-23 (pedido do usuário: "sem mais cada janela uma classe isolada", "faz cada coisa ter uma classe … virtual até chegar na classe Draw", "as limitações do qml joga pra c++"), nenhuma janela escolhe o próprio visual. O que ela parece vem de uma classe C++ (`src/draw.h`, `src/drawwindows.h`), e o QML só desenha:

```
Draw                 (abstrata: raio, tom, sombra)
└── DrawWindows      (abstrata: o vidro, igual para todas: transparência do slider, desfoque, alcance, saturação)
    ├── DrawDialog   raio 16, sombra funda, luz do topo   → AppDialog e filhos, ErrorPopup, SettingsPanel, SettingsInfo
    ├── DrawMenu     raio 4, ash-400                      → SmoothMenu (todo menu, o ⋮ do ItemActions incluso)
    ├── DrawPanel    quadrado, luz do topo                → as gavetas (MediaDrawer)
    └── DrawBar      quadrado                             → trilho, linha do topo da Home, cabeçalho das gavetas
```

- **O renderizador é um só:** `GlassSurface { draw: DrawX {} }`. Um `Popup`/`Menu` o usa como `background:`; um painel o põe por baixo do conteúdo. Nada de `RectangularShadow`, tint ou gradiente próprio numa janela.
- **"Virtual" é C++:** cada tipo sobrescreve as funções virtuais de `Draw`/`DrawWindows`. No QML não se sobrescreve função (a categoria compiler do qmllint ficaria suja), e um `Popup` não pode herdar de um `Item`. Por isso a árvore é C++. Classes QObject não podem ser templates (o moc não as lê).
- **A transparência é uma só:** `Preferences::glassTransparency` (de 0 a 0,8, passo 0,05, padrão 0,2), o slider de Configurações → Aparência.
- **As duas gavetas são filhas do `MediaDrawer.qml`** (pedido do usuário: "faz as duas gavetas serem filhas da mesma classe garantindo consistência"): a moldura, o vidro, o cabeçalho que se esconde e a área da lista estão nele; `PlaylistInfo` e `FileBrowserPanel` só dão `headerItems` e `body` (e a de arquivos, `fromLeft`, `bodyTop`, `headerKept`).
- Os popups de velocidade e de volume (`MediaControls`) ainda desenham o próprio fundo: o `GlassSurface` mora no módulo `MediaPlayer`, que importa o `MediaControls`, não o contrário.

## Cores: a classe `Colors` e o modo claro

Desde 2026-11-23 (pedidos do usuário: "cria a classe colors que já armazena a paleta do app e do estilo vkashes", "cria um modo claro", "coloca menos cores, só as listadas na paleta do vkashes", "põe as cores dentro de um enum", "troca o white de fundo por clearglass", "e cria o darkglass com a mesma lógica"), toda cor do app é uma das 37 do enum `Colors::Color` (`src/colors.{h,cpp}`), transcritas da prancheta "Paleta" de https://claude.ai/artifact/DNCjt3whAMbhijz7EWqdQn: a rampa ash (9), os tons Vulkan (8), os dois vidros (`ClearGlass`, `DarkGlass`) e os 18 papéis do app. Uma tabela guarda a metade escura e a clara de cada uma; `Colors::of(Colors::X)` dá a do tema em uso.

- **O tema** é `Preferences::theme` (Escuro, Claro, Como o sistema; Configurações → Aparência → Tema). `Colors::lightTheme()` o lê a cada consulta, então o C++ (a árvore `Draw`) e o QML veem sempre o mesmo.
- **O QML lê** `Colors.<papel>` (o singleton) ou `Config.<papel>`, que só repassa nomes da paleta; `Config.activeTheme` segue o tema (o `Material.theme` e os ícones `_Dark.svg`). Nenhuma cor nova no QML: um toque é `currentLineColor`/`pressedColor`, uma borda `ash500`, um nome esmaecido `secondaryTextColor`.
- **O vidro é um material da paleta:** as janelas têm `DarkGlass` no escuro e `ClearGlass` no claro (nunca branco opaco), cada um com alfa próprio (0,85); o slider de transparência multiplica por cima. Com o vidro desligado, o tom sem o alfa.
- **Sombras:** `Config.shadowColor` (ash-50 no escuro, navy no claro) com o alfa vezes `Config.shadowStrength` (1 no escuro, ¼ no claro).
- **Ficam escuros nos dois temas:** o player, o que fica sobre imagens (fichas, faixas de nome, toasts) e os véus; ali o branco continua branco.
## Sombras

- **Sempre suaves:** a `RectangularShadow` (`QtQuick.Effects`), cujo falloff o shader calcula, e não gradientes com paradas, que mostram degraus no tom escuro (o usuário, 2026-11-20: "suaviza as sombras, estão com um aspecto de escada").
- A sombra de uma barra é a `BarShadow`, que tem um teste de pixels em `tst_ui_glass` (cada linha um pouco mais clara que a de cima).
- A sombra sai junto com a camada dela (`shown`) e nunca fica para trás.
- Nunca preto puro: a cor das sombras parte de `Config.depthColor`.
