# O mosaico universal

O usuário, 2026-12-16: "o mosaico que você fez só está funcionando na página home. Então cria uma classe universal para o mosaico e aplica em tudo, inclusive nas playlists e no explorador de arquivos." E, sobre o reordenar: "Você pode implementar o reordenamento na própria classe do mosaico e as gavetas só exibirem, em vez de ser a página inteira. Tipo, você cria a página também, mas uma versão que tipo só serve as gavetas. Pode ser um delegate de comunicação entre as classes."

## Intenção

O mosaico de verdade (colunas, cada imagem inteira, a próxima na coluna mais curta, Auto ou 1 a 4 colunas, Uma coluna com o arquivo inteiro) só existe na Home: o `MasonryLayout` aceita só o `HomeStream`. Nas gavetas (a playlist, o explorador de arquivos, os Downloads) o "Mosaico" é outro, o do `TileLayout`, em linhas. O mosaico passa a ser um só, em todo lugar.

## O que muda

- **`MasonryLayout` aceita qualquer lista** (`model`, um `QAbstractItemModel`): o formato de cada item vem do papel `aspect` (que as listas das gavetas já têm, e o `HomeStream` passa a ter), e cada quadro do mosaico leva os papéis do item (os do modelo de origem, repassados) mais o lugar dele (`tileX`, `tileY`, `tileWidth`, `tileHeight`) e `sourceRow`. O `stream` sai: a Home passa o `HomeStream` como `model`.
- **As pastas são faixas de largura inteira:** um item com `isFolder` verdadeiro (o explorador) vira um cabeçalho que corta as colunas (`headerHeight` de altura, recuado por `depth × indent`), e os arquivos depois dele recomeçam o mosaico embaixo, na largura inteira (como no `TileLayout` desde 2026-11-16).
- **O reordenar mora no mosaico** (o pedido): `beginDrag(sourceRow)`, `dragTo(x, y)` e `endDrag()`/`cancelDrag()`. Enquanto o dedo arrasta, o item vai, na ordem, para o lugar do quadro sob o dedo, e o mosaico se arranja de novo (os outros quadros andam); ao soltar, o mosaico chama a lista. A conversa entre as classes é um `owl::HDelegate<void(int, int)>` (owl-stl): o mosaico não conhece a lista, só o delegate, ligado a uma interface pequena, `Reorderable` (`move(from, to)` nas linhas que o mosaico vê). A `PlaylistSearch` a implementa, levando as linhas dela às da playlist (`listRow`). Sem lista que reordena, ou com uma busca digitada, o arrastar não começa (`canReorder`).
- **Onde a lista parou:** `sourceRowAt(y)` (o primeiro item no alto) e `yOf(sourceRow)`, para as gavetas guardarem e voltarem por item, como hoje.
- **`active`:** fechada a gaveta, o mosaico não guarda quadros, como o `TileLayout`.
- **Duas peças de QML:** a página (`HomeMasonry.qml`, a da Home, como hoje, sobre o mosaico genérico) e uma versão só para as gavetas (`MasonryView.qml`): a rolagem, os quadros e os cabeçalhos que a gaveta dá (os mesmos `tileDelegate` e `headerDelegate` do `TileView`), o segurar-e-arrastar repassado ao mosaico, e as mesmas funções de lugar do `TileView` (`toTop`, `showTop`, `topSourceRow`, `showSourceRow`, `topScrolled`). Na gaveta, o modo Mosaico mostra o `MasonryView`; Quadrado, Duas por linha e Lista continuam no `TileLayout`.
- **As colunas em toda lista:** o menu de visualização das gavetas (`TileViewModes`) passa a oferecer Auto e 1 a 4 colunas, guardadas com o modo (`views/<key>/columns`).

## Abordagens

1. **(Escolhida) Generalizar o `MasonryLayout`** e pôr o reordenar nele: uma classe, testada uma vez, para todas as listas.
2. Refazer o Mosaico dentro do `TileLayout`: ele monta linhas para uma `ListView`, e colunas de alturas diferentes não cabem em linhas.
3. Um adaptador por lista que a faça parecer o `HomeStream`: três adaptadores em vez de uma classe.

## Decisões minhas (para o usuário conferir)

- O arrastar começa ao segurar um quadro (o tempo de segurar dos gestos, 400 ms) e só nas listas que reordenam (a playlist sem busca).
- O lugar de destino é o quadro sob o dedo; fora de qualquer quadro, o mais perto acima.
- Os Downloads ganham o mosaico, sem reordenar.
- (Na implementação) As colunas ficam em `views/<key>Columns`, não em `views/<key>/columns`: no QSettings uma chave não pode ser valor e grupo ao mesmo tempo, e `views/<key>` já guarda o modo.
- (Na implementação) Num vídeo, segurar a imagem mostra as cenas, como antes; o arrastar (e o menu) começa segurando a faixa do nome, a mesma em que o menu já abria.
- (Na implementação) Segurar e soltar sem mover abre o menu do item, como em toda lista; o mosaico só move depois de 12 px.
- (Na implementação) Na largura do celular, o Auto põe duas colunas na gaveta (antes, um quadro por linha); a Uma coluna devolve o de antes.

## Testes

- `tst_masonrylayout`: uma lista qualquer com `aspect`, os papéis repassados, as faixas de pasta, o reordenar (a ordem durante o arrasto, o `move` chamado ao soltar, nada ao cancelar), `sourceRowAt`/`yOf`, `active`.
- Telas (`tst_ui_*`): a playlist, o explorador e os Downloads no Mosaico, rolando, trocando as colunas e tocando num quadro; na playlist, segurar e arrastar um quadro e conferir a ordem nova na playlist.
