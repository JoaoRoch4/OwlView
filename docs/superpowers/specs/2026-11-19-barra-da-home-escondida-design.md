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
