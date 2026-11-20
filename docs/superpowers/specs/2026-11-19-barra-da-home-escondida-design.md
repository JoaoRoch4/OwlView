# A barra da home se esconde por completo

2026-11-19, pedido do usuário: "faz a barra lateral se retrair por completo
automaticamente ou com um gesto para a esquerda e voltar com um gesto para a
direita".

## Intenção

A barra lateral da tela inicial (`HomeRail`) hoje tem dois estados: recolhida
(36 dp, os ícones) e aberta (124 dp, os nomes). Ela ganha um terceiro,
**escondida (0 dp)**, para a lista ocupar a tela toda. Só na home: as gavetas
e o player não mudam.

## Comportamento

- **Inatividade:** 300 ms sem nenhum toque na home e a barra desliza até 0 dp,
  esteja ela recolhida ou aberta. A contagem começa quando o dedo sai da tela;
  qualquer toque na home (rolar, tocar, arrastar) a reinicia. Com um menu da
  barra aberto (Ordenar, Visualização) ela para, e recomeça quando ele fecha.
  O tempo fica numa constante só.
- **Os gestos valem na tela inteira da home** (o usuário), não só sobre a
  barra ou na borda, com duas exceções: uma miniatura segurada (a prévia de
  cenas do `SceneThumbnail`, onde deslizar move o vídeo, o `PreviewRub`) e as
  fileiras horizontais de "Para você" (`HomeRow`), que rolam para os lados
  (proposta do Claude: sem isso elas deixariam de rolar).
- **Gesto para a esquerda:** aberta → recolhida → escondida.
- **Gesto para a direita:** escondida → recolhida → aberta, seguindo o dedo
  (as regras do `EdgeDrag`: passado um terço, ou um flick).
- A borda esquerda: a home passa a reservar a faixa de 200 dp do meio
  (`SystemGestures.excludeSideBands`, que hoje dá 0 na home), para o gesto
  começar também ali; fora dela a borda continua sendo o Voltar do Android.
- Ao abrir a home a barra aparece recolhida e a contagem começa.
- O conteúdo ganha a largura da barra uma vez só, no fim da animação (as
  grades se reorganizam a cada mudança de largura e perdem a rolagem).

## Abordagens

- **Escolhida:** um estado `hidden` no `HomeRail`, com a largura animada de 36
  para 0; o `ColumnLayout` da home segue a largura assentada da barra, não a
  animada. Os gestos são um `DragHandler` horizontal sobre a home inteira,
  que cede às fileiras horizontais e à miniatura segurada.
- Descartada: a barra por cima do conteúdo, que nunca muda de largura. Ela
  cobriria os primeiros 36 dp das grades enquanto visível.
- Descartada: o gesto só na borda esquerda. O usuário quer a tela inteira.

## Testes (Qt Test, pela tela)

- Sem toque, a barra chega a 0 dp; um toque antes dos 300 ms adia.
- Arrastar para a esquerda no meio da grade a esconde; para a direita a traz
  de volta recolhida, e outra vez a abre.
- Arrastar sobre uma fileira de "Para você" rola a fileira e não mexe na
  barra; deslizar uma miniatura segurada move a prévia e não mexe na barra.
- Escondida, o conteúdo começa na margem segura esquerda.

## Fica com o construtor

Como detectar "qualquer toque na home" sem roubar os eventos dos filhos
(provavelmente um `TapHandler`/`PointHandler` passivo na raiz); como
`Main.qml` pede a faixa da borda quando a home está visível.

## Adendo de 2026-11-19: o cabeçalho B e as gavetas

Pedidos do usuário na mesma conversa (design em
https://claude.ai/artifact/KRkvJ1rgE2NpafqpMpkSU3, ele escolheu o **B**):

- **O bloco do meio da barra sobe para o cabeçalho da home** ("esse sort e
  formato põe em cima"): Ordenar, Visualização (um toque a próxima, segurar
  as quatro), Títulos (i) e Adicionar esta pasta saem da `HomeRail` e entram
  na linha do título, antes da busca, cada um só onde se aplica (como hoje).
  A barra lateral fica só com a navegação. As linhas de topo das listas
  (`HomeListBar`) perdem os mesmos botões e ficam só com o título.
- **O cabeçalho da home recolhe com a barra:** some e volta junto com ela
  (300 ms sem toque, arrasto para a esquerda; arrasto para a direita traz).
  Um menu do cabeçalho aberto segura os dois.
- **Os cabeçalhos das gavetas** (playlist e arquivos: a linha de botões e as
  abas) somem 300 ms depois do último toque na gaveta e **voltam ao puxar a
  lista para baixo estando no topo** (o `verticalOvershoot` da `TileView`).
  Sem gesto lateral nas gavetas. A busca aberta segura o cabeçalho; ao abrir
  a gaveta ele aparece e a contagem começa no primeiro toque (chamada do
  Claude: sem isso ele sumiria antes de a pessoa ler).

## Adendo de 2026-11-20: o Vulkanic Ashes no app, etapa 1

Design system: https://claude.ai/artifact/R6MSLbq6Zs6wCxqzgNTHY9 (importado
para esta conta); telas: https://claude.ai/artifact/K4GVZ7jeShiwz2tViJ66fG.
Respostas do usuário: **em etapas**; **desfoque em todos os painéis**; **o vidro
e o desfoque como opções nas Configurações**; **a lista rola por baixo do
cabeçalho da home**; **com animações de saída**; **a sombra segue a animação**.

**Etapa 1 (esta):**
- `Config.qml`: os valores escuros do Ashes nos papéis que já existem
  (`mainColor` #131313, `highlightColor` #888888, `drawerColor`, `frameColor`
  #252525, `overlayColor`, `activeColor` `vulkan-deep` #2d3b6a…) e os papéis
  novos (`railColor`, `railGlassColor`, `topBarGlassColor`, `drawerGlassColor`,
  `depthColor` = `ash-50` #0e0e0e). Os cinco SVG pintados de #9E9E9E ficam
  desencontrados do `highlightColor` novo: conhecido, vai para a etapa 2.
- **Opções** (Configurações → Aparência): "Vidro" (`Preferences::glass`) e
  "Desfoque" (`Preferences::glassBlur`, desativado com o vidro desligado). Os
  dois começam ligados. Vidro desligado: as superfícies opacas de hoje.
- **Vidro** (`GlassSurface.qml`, um só, usado pela barra, pelo cabeçalho da
  home e pelas duas gavetas): o desfoque do que está atrás
  (`ShaderEffectSource` + `MultiEffect`, `textureSize` reduzido, vivo só
  enquanto o painel aparece), a cor translúcida, o reflexo de 135°
  (`QtQuick.Shapes`), o grão (um SVG pequeno em `Image.Tile`) e a borda de luz.
  A fonte nunca contém o painel: a barra e o cabeçalho desfocam a lista; as
  gavetas, a `home` quando ela está na tela, senão o `videoOutput`.
- **Profundidade**: `gradient-depth` sobre o conteúdo da home,
  `gradient-depth-panel` nas gavetas, a sombra da barra e das miniaturas
  (`RectangularShadow`, para a direita), a faixa sob o cabeçalho e as abas
  (`gradient-bar-shadow` com a máscara `gradient-fade-down`, `MultiEffect`).
- **A lista rola por baixo do cabeçalho**: ele flutua sobre a lista, e cada
  lista da home ganha um `topMargin` do tamanho dele (`topInset`).
- **Saída animada**: barra, cabeçalho e cabeçalho das gavetas saem deslizando,
  perdendo opacidade e o desfoque, em `InCubic` (a entrada segue `OutCubic`);
  as sombras andam e somem junto com o painel.
- **Medir no celular** os quadros por segundo com o desfoque, sobre vídeo.

**Etapa 2 (depois):** o tema claro e a opção Aparência de tema, os 86 hex
soltos, o `DrawerHeader` de 4 botões, os SVG #9E9E9E.
