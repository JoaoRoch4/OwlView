# A janela de tags

Data: 2026-12-09. Pedido do usuário, em conversa (brainstorming): "Faz a janela de tags". É a terceira das três coisas que as tags iam ganhar (o usuário, 2026-12-08: "no futuro vai ter pesquisa por tags, índice de tags e uma janela só para as tags"); a pesquisa está pronta (`2026-12-08-pesquisa-por-tags-design.md`, 0.0.59 a 0.0.71).

## Por quê

A pesquisa da Home acha uma mídia por tag, mas só quem já sabe o nome da tag consegue usá-la: as sugestões só aparecem depois de duas letras. A janela mostra **todas as tags do acervo** (as que vieram dos downloads do Image Board Helper e as de dentro dos arquivos), com quantas mídias têm cada uma, e monta uma pesquisa com toques: o caminho de quem quer explorar o acervo em vez de lembrar nomes.

O desenho dela já existe: o canvas "OwlView · Janela de Tags" (https://claude.ai/artifact/QBWQUvnHdYhSaftEQsXpie, 2026-12-08), artboard `Main.dc.html`.

## Objetivos

1. **A janela do canvas, no app:** um painel com "Tags" e o total no alto e o ✕; o filtro por nome; os chips de namespace com a contagem (Todas, Geral, Character, Series, Creator, Meta, Rating); a linha com quantas tags aparecem e a ordem (Mais usadas ou A–Z); a lista, cada linha com o nome (o `_` como espaço), o namespace na cor dele e a contagem; embaixo, as tags escolhidas e o botão **Pesquisar**.
2. **Um toque numa linha alterna**: incluída (`+`, o fundo de destaque), excluída (`−`, o nome riscado, a marca vermelha) e solta, nessa ordem (como no canvas).
3. **Pesquisar** fecha a janela e abre a pesquisa da Home com a consulta montada: as incluídas como termos (`blonde_hair`, `creator:fulano`) e as excluídas com o `-` (`-short_hair`). Os filtros da barra (tipo, mínimo de termos) ficam como estavam.
4. **Duas entradas** (o usuário escolheu as duas, 2026-12-09):
   - um botão **#** na linha da barra de pesquisa da Home, ao lado do ☆ e do ⌄, visível durante a pesquisa: a janela abre com as tags que a barra já tem marcadas (`blonde -short_hair` abre com `blonde` incluída e `short_hair` excluída);
   - uma linha **Tags** no trilho da Home, logo depois de Search: a janela abre vazia, a qualquer hora.
5. **Tudo em memória ao abrir** (o caminho que o usuário aprovou): o filtro, os chips, a ordem e os toques respondem na hora, sem ir ao banco a cada letra.
6. **Um cache em JSON das tags, que o banco alimenta** (o usuário, 2026-12-09: "Pode ser um cache em JSON e também o estado da janela. Aí, por exemplo, o DB ele acaba sempre alimentando o JSON, que vai ser a fonte mais rápida de consulta do programa"): o `media.db` continua a fonte de verdade, e toda mudança nas tags dele reescreve o `tags.json`, que é o que a janela lê primeiro. Lido e escrito pelo reflect-cpp (o JSON dele, o yyjson, que o app já usa).
7. **O estado da janela** guardado num JSON (o mesmo pedido): a ordem escolhida e o último namespace.

## Fora deste trabalho

- **O YAML.** O usuário propôs o leitor de YAML do reflect-cpp; ficou o JSON, porque o YAML do reflect-cpp passa pela yaml-cpp (lenta, e uma dependência nova no celular e na nuvem), e o rápido do reflect-cpp é o JSON, que o app já usa (o usuário aceitou o JSON na mesma conversa).
- O índice de tags como tela à parte (o terceiro do plano do usuário): a janela já lista todas as tags com as contagens; se o índice for outra coisa, ganha um desenho próprio.
- Editar, renomear ou apagar tags; siblings e parents (Hydrus).
- Os grupos `~` e o `*` pela janela: ela monta só incluídas e excluídas; quem quiser o "ou" escreve na barra.
- As tags no escopo de uma playlist ou de uma pasta (a janela é do acervo inteiro, como a pesquisa da Home).

## O que seria um fracasso mesmo funcionando

- A janela demorar a abrir ou engasgar ao digitar no filtro, com dezenas de milhares de tags.
- O cache mostrar tags que já não existem, ou faltar uma tag nova, sem nunca se corrigir.
- Ler o banco ou gravar o JSON na thread da GUI (a regra do projeto: os ANRs de 2026-10-18).
- Pesquisar e a barra não achar o que a janela mostrou (uma tag com namespace escrita sem ele, um `_` trocado por espaço).

## Restrições

- **QML só para UI:** a lista, o filtro, as contagens, a ordem, as marcas e o texto da pesquisa são C++; o QML mostra e repassa os toques. Tipos para o QML são `Q_GADGET` com `QML_VALUE_TYPE`, todo `Q_PROPERTY` é `FINAL`, a categoria compiler do qmllint fica limpa.
- **Nada de disco na thread da GUI**; o banco só fora dela.
- **Toda janela é uma filha da `DrawWindows`** (`src/presentation/style/drawwindows.h`), com o vidro, a luz e a sombra do app; tudo em camadas (`docs/design.md`).
- **Estilo Material**, escuro, nenhum preto puro; ícones em pares `X.svg`/`X_Dark.svg`, desenhados por nós.
- **Testes na nuvem, inclusive pela tela** (a regra do usuário: o teste refaz o que o usuário faz).
- Textos em inglês (`qsTr`/`tr`), traduzidos no `i18n/qtmediaplayer_pt_BR.ts`.

## Caminhos considerados

1. **Todas as tags na memória ao abrir.** Uma leitura fora da tela traz as tags (nome, namespace, contagem) para um model C++; filtro, chips, ordem e marcas rodam em C++ sobre a lista. Instantâneo a cada letra; poucos MB mesmo com dezenas de milhares de tags; a lista do QML só desenha as linhas visíveis. Um download que termina com a janela aberta só aparece na próxima abertura.
2. **Uma consulta ao banco a cada mudança**, em páginas, com a resposta velha descartada (como as sugestões). Escala para qualquer acervo e mostra sempre o banco atual, mas pede paginação e gerações, e cada letra espera o banco.

**Escolha do usuário: o 1**, a recomendação do Claude, **com um cache em JSON** como a fonte de leitura (o objetivo 6). Nota do Claude, dita na conversa: ler as tags do SQLite já leva poucos milissegundos; o ganho do JSON é pequeno, e o que ele pede é cuidado com a validade (abaixo).

## O desenho

### O cache: `tags.json`

- **Onde:** na pasta de cache do app (`QStandardPaths::CacheLocation`), como a tabela das miniaturas: é dado derivado, que o banco refaz; se o Android limpar o cache, a próxima abertura o refaz.
- **O que guarda** (reflect-cpp, `rfl::json`):

  ```json
  {"version": 1, "stamp": 4182,
   "tags": [{"name": "blue_eyes", "ns": "", "uses": 812}, …]}
  ```

  Os registros são os próprios tipos de valor do app, sem uma cópia só para o arquivo (o usuário, 2026-12-09: "as classes virtuais, elas já são perfeitas para usar como a estrutura de dados do Reflect"; abaixo, "Uma estrutura só"). Só as tags com `uses > 0`, na ordem de `uses` decrescente e depois do nome. `version` é o formato do arquivo (outro valor: o arquivo é refeito); `stamp` diz de que estado do banco ele saiu.
- **O carimbo no banco:** o esquema 4 do `media.db` (só acrescenta, como o 3) ganha uma tabela de uma linha, `tag_stamp (n INTEGER)`, que os mesmos gatilhos do `uses` (`AFTER INSERT`/`AFTER DELETE` em `media_tags`) sobem de um. `MediaDb::tagStamp()` lê o número; `MediaDb::allTags()` devolve as tags com `uses > 0` e o carimbo, na mesma leitura (sob a trava).
- **Quem escreve: o banco alimenta o cache.** O `MediaDb` sabe quando grava tags (`putPost`, `putFileTags`). Depois de uma gravação dessas ele pede ao `TagCache` (`src/library/database/tagcache.{h,cpp}`) que se refaça, **na thread de escrita do próprio banco** (a `writer_` do `moveLater()`), com uma espera de 2 s que junta as gravações seguidas (a primeira importação grava lotes de 50 em sequência): o `TagCache` lê `allTags()` e grava o JSON com `QSaveFile`. Nunca na thread da GUI.
- **Quem lê: a janela, o cache primeiro.** Ao abrir, uma thread de trabalho lê o `tags.json` e a janela mostra a lista. Em seguida, na mesma thread, compara o `stamp` com o `MediaDb::tagStamp()`: igual, pronto; diferente, ausente, quebrado ou de outra `version`, lê o `allTags()` do banco, troca a lista na janela (sem perder o filtro, o chip nem as marcas) e pede ao `TagCache` que reescreva o arquivo. Assim o cache nunca fica errado por muito tempo: no pior caso (o app morto antes da espera de 2 s), a próxima abertura mostra o velho por um instante e se corrige.
- **Na partida:** ao fim da passada de tags do índice (`MediaIndex::tagsPassEnded`), o `TagCache` confere o carimbo e se refaz se ele mudou, para a primeira abertura já achar o arquivo em dia.

### Uma estrutura só: os tipos de valor como registros do reflect-cpp

O reflect-cpp lê e escreve um *agregado*: uma struct com os campos públicos, sem construtor próprio e sem funções virtuais. Os tipos de valor do app (`Q_GADGET` com `QML_VALUE_TYPE`, como o `savedSearch`) são agregados: o `Q_GADGET` só acrescenta membros `static`, que não contam. Já as classes de hierarquia (a `DrawWindows` e as filhas, os `QObject`, os models) não servem: têm funções virtuais, não se copiam e guardam estado de tela, não dados.

Hoje cada arquivo tem uma struct paralela com `std::string` (o `StoredSearch` do `savedsearches.cpp`), porque o reflect-cpp não conhece o `QString`. Este trabalho acrescenta um `rfl::Reflector<QString>` (`src/core/qtreflect.h`, novo, ao lado do `StateFile`: o `QString` lido e escrito como texto UTF-8), e então **uma estrutura só** atravessa o caminho inteiro:

- **`TagEntry`** (`tagEntry` no QML; `name`, `ns`, `uses`): o que o `MediaDb::allTags()` devolve, cada registro do `tags.json` e cada tag que o `TagBrowser` guarda. Ele substitui o `MediaDb::TagUse` das sugestões, que tem os mesmos três campos.
- **`TagCacheFile`** (`version`, `stamp`, `tags`: uma `std::vector<TagEntry>`), o arquivo inteiro.
- **`TagWindowState`** (`byName`, `space`), o `tagwindow.json`.

Os nomes no JSON são os dos campos (`name`, `ns`, `uses`, `byName`, `space`). As structs paralelas que já existem (`StoredSearch` e as outras) ficam como estão; trocá-las pelo `Reflector` é outra tarefa, que vai para o `TODO.md`.

### O estado da janela: `tagwindow.json`

Pelo `StateFile` (`AppDataLocation`, escrito fora da GUI, a regra do projeto), com o reflect-cpp: a ordem (`"uses"` ou `"name"`) e o último namespace escolhido. O filtro e as marcas não ficam: cada abertura começa limpa (ou com as tags da barra, pelo **#**).

### O model: `TagBrowser`

`src/library/search/tagbrowser.{h,cpp}` (`owl::library::search`), um `QAbstractListModel` para a lista e propriedades para o resto:

- **Linhas** (as tags que passam pelo filtro e pelo chip, na ordem): papéis `name` (como o banco guarda), `label` (o `_` como espaço), `ns`, `uses` e `mark` (0 solta, 1 incluída, 2 excluída).
- **O filtro** (`filter`, escrito pelo campo): minúsculo, os espaços como `_`, e a tag passa se o nome **contém** o texto (como no canvas).
- **Os chips** (`spaces`, uma lista de `tagSpace`: `id`, `count`, `on`): Todas e os seis namespaces (`""` é o Geral; `character`, `series`, `creator`, `meta`, `rating`). A contagem é das tags do acervo em cada um, sem o filtro (como no canvas). Um namespace sem tag nenhuma continua no chip, com 0. Os `id` dos chips são `all` e `general`, e os outros o próprio namespace; `general` filtra as tags de `ns` vazio (o `tagwindow.json` guarda o `id`).
- **A ordem** (`byName`): Mais usadas é `uses` decrescente e depois o nome; A–Z é o nome (`naturalCompare`, `naturalorder.h`).
- **Os totais:** `total` (todas as tags) e `shown` (as linhas de agora).
- **As marcas:** `cycle(row)` alterna solta → incluída → excluída → solta; `picked` (uma lista de `pickedTag`: `name`, `ns`, `excluded`) na ordem em que foram marcadas; `clear()`.
- **De e para a barra:**
  - `begin(barText)`: limpa as marcas e marca as tags que a barra já tem. Um termo simples (`blonde`, `creator:fulano`) que é o nome exato de uma tag do acervo vira incluída; um `-termo` assim vira excluída. Se o nome existe em mais de um namespace e o termo não diz qual, marca todas as com esse nome (a pesquisa as acha todas do mesmo jeito).
  - `searchText()`: o texto que vai para a barra. Primeiro as palavras da barra que não viraram marca (pedaços de título, grupos `~`, prefixos `*`), como estavam; depois as incluídas, depois as excluídas com o `-`. Uma tag de namespace vai como `ns:nome`; uma geral, só o nome. Pela entrada do trilho, a barra de partida é vazia.
- **A carga:** `load()` lê o cache e depois o banco (acima) num `QThreadPool` próprio, com um número de geração para descartar uma resposta de uma abertura anterior; `loading` diz se a primeira lista ainda não chegou.

### A janela

- `MediaPlayer/TagWindow.qml`, um `Popup` modal (`focus: true`: o Voltar do Android a fecha antes de tudo, como os outros popups) sobre um tipo novo, **`DrawTagWindow`**, filho da `DrawWindows` em `drawwindows.h`: a forma do canvas (até 324 dp de largura e 680 de altura, com 18 dp de margem dos lados numa tela menor; cantos de 16), o vidro, a luz e a sombra do app.
- **As medidas e a ordem do canvas** (cabeçalho de 56, campo de 40, chips de 32, linhas de no mínimo 48, rodapé com as escolhidas e o botão de 40); **as cores do app**: os pontos dos namespaces pela `Colors.tagColor(ns)` (a mesma das sugestões, em vez dos hex do canvas), o destaque de uma linha incluída e de um chip ligado pelo tom de seleção do tema, a marca de excluída pela cor de erro do tema. Os textos pelos tipos da `DrawText`.
- **Rolar não marca:** só um toque sem arrastar marca uma linha (como a lista de sugestões).
- **Vazios:** com o filtro sem resultado, "No tag with that name" (o canvas); com o acervo sem tag nenhuma, "No tags yet" e uma linha dizendo que as tags chegam com os downloads do Image Board Helper e de dentro dos arquivos. Sem nada marcado, o rodapé mostra "Tap a tag to search for it; again to exclude it" e o Pesquisar fica desligado (a opacidade do canvas).
- **Entradas:** o **#** (`icons/tag.svg`/`tag_Dark.svg`, novos) na linha da barra da Home, depois do ⌄; a linha **Tags** no trilho (`HomeRail.qml`, `key: "tags"`, depois de `search`), com o mesmo ícone. As duas chamam `TagBrowser::begin()` (com o texto da barra ou vazio) e abrem a janela.
- **Pesquisar:** a Home abre a pesquisa se não estava aberta, põe o `searchText()` no campo (o cursor no fim), e a busca corre como se tivesse sido digitada; a janela fecha.

### Onde mora cada coisa

- `src/core/qtreflect.h` (novo): o `rfl::Reflector<QString>`.
- `src/library/database/`: o `TagEntry` e o `TagCacheFile` (num header próprio, `tagentry.h`), o esquema 4 (`tag_stamp`), `MediaDb::tagStamp()` e `allTags()`, o pedido ao `TagCache` depois das gravações de tags; `tagcache.{h,cpp}` (novo).
- `src/library/search/tagbrowser.{h,cpp}` (novo).
- `src/presentation/style/drawwindows.{h,cpp}`: o `DrawTagWindow`.
- `MediaPlayer/TagWindow.qml` (novo, no `CMakeLists.txt` do módulo), `HomeScreen.qml` (o **#** e o Pesquisar), `HomeRail.qml` (a linha Tags), os ícones.
- `docs/file-index.md`, `docs/api/namespaces.dox`, o `.ts`.

## Testes (Qt Test, na nuvem)

- `tst_mediadb`: o esquema 4 sobre um banco do 3 (nada se perde, o carimbo começa); o carimbo sobe a cada tag ligada ou desligada de uma mídia; `allTags()` sem as de `uses` 0, na ordem.
- `tst_qtreflect`: um `QString` com acentos, aspas e emoji vai e volta pelo JSON; um `TagEntry` e um `TagCacheFile` vão e voltam iguais (o `operator==` defaulted).
- `tst_tagcache`: refazer grava o JSON com o carimbo; várias gravações seguidas juntam-se numa escrita; um arquivo ausente, quebrado ou de outra `version` é refeito; nada escrito na thread da GUI.
- `tst_tagbrowser`: o filtro (`blue eyes` acha `blue_eyes`), os chips e as contagens, as duas ordens, o `cycle`, o `begin()` com termos simples, excluídos, com namespace, com nome repetido em dois namespaces e com palavras que não são tags; o `searchText()` (as palavras guardadas primeiro, `ns:nome`, o `-`); a lista trocada pelo banco sem perder filtro, chip e marcas; a resposta de uma abertura anterior descartada.
- `tst_ui_tagwindow` (pela tela): abrir pelo trilho; digitar no filtro e ver a lista mudar; tocar num chip; tocar numa linha uma vez (incluída) e outra (excluída) e ver o rodapé; rolar a lista sem marcar nada; Pesquisar e ver o texto na barra da Home e o resultado; abrir pelo **#** com `blonde -short_hair` na barra e ver as duas marcadas; o Voltar fechando a janela.

## Decisões menores (do Claude, a conferir na leitura)

- **O cache na pasta de cache**, não na de dados: é refeito do banco, e o Android pode limpá-lo.
- **O cache não passa pelo `StateFile`**, ao contrário da regra "toda lista salva passa por ele": o `StateFile` tira a fotografia do estado na thread da GUI, e isso traria as dezenas de milhares de tags para ela só para escrevê-las. O `TagCache` lê o banco e grava com `QSaveFile` na thread de escrita do banco, o que guarda o motivo da regra (nada de disco na GUI). O estado da janela, pequeno, passa pelo `StateFile`.
- **O carimbo pelos gatilhos**, e não a data do arquivo do banco: o SQLite muda o arquivo por qualquer gravação, e só as tags interessam.
- **As contagens dos chips sem o filtro**, como no canvas.
- **As cores e o vidro do app** no lugar dos hex do canvas (o azul do alto, o `#2d3b6a`): a janela é uma `DrawWindows` como as outras, e o canvas é anterior a elas terem um só desenho.
- **O filtro e as marcas não ficam guardados** entre aberturas; só a ordem e o namespace.
- **Uma tag com `uses` 0** (todas as mídias dela saíram) não aparece.
- **O `Reflector<QString>` num header próprio** do `core/`, incluído por quem lê ou escreve JSON com `QString`; não vai ao PCH, que não leva headers do projeto.

## O que fica para quem constrói

- Os nomes exatos das funções e dos papéis; o tamanho da espera do `TagCache` (2 s é o ponto de partida).
- Como o `MediaDb` chama o `TagCache` sem que um dependa do outro nos testes (um ponteiro de função, como o `TagReader` do `MediaIndex`, ou um sinal).
- A animação de abrir e fechar (a das outras janelas).
- O ícone da tag, desenhado no estilo dos outros (`docs/design.md`).
