# A pesquisa da Home no banco: título e tags, com sugestões

Data: 2026-12-08. Pedido do usuário, em conversa (brainstorming): "faz o design de integração da barra de pesquisa com o sqlite3 db". É a parte 3 do `2026-11-25-tags-do-imageboard-design.md` ("a busca por tags na tela, E/NÃO, autocompletar"), que ficou com um design próprio.

## Por quê

Os arquivos que o usuário baixa pelo Image Board Helper já trazem as tags do post gravadas dentro deles e no `media.db`, mas "sem função nenhuma" (o usuário): nada as lê nem as procura. Ele quer achar a mídia como acha no booru, digitando `blonde blue_eyes`. E as tags são a base de três coisas planejadas (o usuário, 2026-12-08: "no futuro vai ter pesquisa por tags, índice de tags e uma janela só para as tags"): esta pesquisa é a primeira.

## Objetivos

1. A barra da Home ("Search all media") procura no `media.db` por **título e por tags**, os dois: primeiro as mídias que casaram pelo título, depois as que casaram pelas tags (o usuário: "os dois, primeiro procura por título depois tags").
2. **Sugestões de tag enquanto digita** (o usuário: "a com sugestões com certeza"), como a barra do Image Board Helper (`ImageBoardHelper/src/search/suggest.ts`, a referência que o usuário apontou).
3. Os **operadores e filtros da barra do IBH**: `-tag` exclui, `~tag` é o "ou", `*` no fim; o tipo (tudo, imagem, vídeo, gif, animado); as pesquisas **recentes** e **favoritas**. **A ordem é o menu de ordenação que a Home já tem** (`HomeSortMenu`, salvo para o app todo; o usuário escolheu, 2026-12-08, contra uma ordem própria da pesquisa como a do IBH): durante a pesquisa ele desempata dentro de cada grupo, com nome, tamanho e tipo também.
4. **A pontuação é quantos termos a mídia atende, calculada em C++** (o usuário: "pontuação por quantidade faz em c++"; "isso mesmo, quantos termos ela atende"). Quem atende mais vem antes, dentro de cada grupo. O filtro "nota mínima" do IBH vira "mínimo de termos".
5. **Todo arquivo baixado pelo IBH alimenta o banco de tags** (o usuário), por toda rota: o intent com os extras `POST_*`, o servidor local (`ScriptBridge`) e a importação de um post.
6. **As outras barras também** (o usuário: "também o autocomplete nas outras barras, por exemplo dentro de uma playlist"): a pesquisa dentro de uma lista da gaveta (`PlaylistSearch`) e a do navegador de arquivos entendem a mesma consulta (título e tags, os operadores) e têm as mesmas sugestões, cada uma **no escopo dela**: procura só no que mostra, e as sugestões e as contagens contam só as mídias dali (`blue_eyes  12` dentro de uma playlist são 12 daquela playlist).
7. **As tags que já estão dentro dos arquivos passam a valer** (o usuário: "os arquivos baixados pelo ibh já vêm com tags mas sem função nenhuma"): elas são lidas e importadas no banco, também as dos arquivos baixados antes desta mudança, e as de um arquivo que chegou por outro caminho (o Firefox).

## Fora deste trabalho

- O índice de tags e a janela só de tags (os outros dois do plano do usuário): este desenho deixa o banco pronto para eles (`tags.uses`, `tag_name_fts`), mas não faz as telas. A janela de tags, uma filha da `DrawWindows`, tem um desenho próprio no canvas "OwlView · Janela de Tags" (https://claude.ai/artifact/QBWQUvnHdYhSaftEQsXpie, 2026-12-08): os chips de namespace com contagem, o filtro, a lista por uso ou A–Z, e um toque que inclui, exclui ou solta a tag, montando a pesquisa que o botão Pesquisar leva para a Home.
- Siblings e parents de tags (Hydrus), e editar as tags de um arquivo pelo app.
- O operador `||` (grupos de "ou" num campo à parte, como no IBH): o `~` na própria barra já faz o "ou", e o celular tem pouco espaço.

## O que seria um fracasso mesmo funcionando

- A tela travar ao digitar: toda consulta ao banco roda fora da thread da GUI, e uma resposta velha (de uma letra antes) é descartada, como no `InfoReader` e no `suggest.ts`.
- Uma tag do booru não ser achada pela grafia que o booru usa: `blue_eyes` com o `_`, `creator:fulano` com o namespace.
- A primeira importação das tags (milhares de arquivos) travar o app ou esquentar o celular: ela roda aos poucos, numa thread, e para quando o app sai da tela.
- A pesquisa de hoje pelo nome deixar de achar o que achava.

## Restrições

- **O banco é o `media.db`** (`MediaDb`, `src/library/database/`): SQLite do vcpkg, uma conexão atrás de um mutex, nada gravado da thread da GUI, e o `MediaIndex` como quem grava o que as passadas acham. As tabelas `media`, `tags (name, type)`, `media_tags` e `media_urls` já existem (esquema 2).
- **O modelo das tags é o do desenho de 2026-11-25:** namespaces `creator:`, `series:`, `character:`, `meta:`, `rating:`; as gerais sem namespace; os nomes como o booru escreve. O **leitor único de tags** (o agente de 2026-12-08, branch `feat/tags`, `docs/superpowers/specs/2026-12-08-tags-design.md`) lê de volta o que o `writeTags` grava; esta pesquisa usa ele e não lê formato nenhum por conta própria.
- **QML só para UI** (a regra do projeto): a leitura da consulta, a pontuação, a ordem e as sugestões são C++; o QML mostra e repassa os toques. Tipos para o QML são `Q_GADGET` com `QML_VALUE_TYPE`, todo `Q_PROPERTY` é `FINAL`, e a categoria compiler do qmllint fica limpa.
- **Testes na nuvem**, inclusive pela tela (a regra do usuário: toda adição é testada no Qt Test, clicando).

## Caminhos considerados

1. **SQL simples e a pontuação em C++.** As tabelas de hoje, um índice no nome da tag, as candidatas por `JOIN`/`LIKE`, a pontuação em C++. Sem dependência nova; rápido no volume do celular.
2. **FTS5, o índice de texto do SQLite.** Rápido em volume grande, acha pedaço de palavra (o tokenizador trigram) e prefixo de tag (`blu*`) pelo próprio índice. Pede a feature `fts5` do port `sqlite3` do vcpkg (o SQLite recompila uma vez no celular e na nuvem), e cuidado com o `_` e o `:` das tags, que o tokenizador padrão quebra.
3. **Tudo em memória**, como a pesquisa da Home de hoje (`HomeFeed::search`): sem SQL por tecla, mas a memória e a partida crescem com as tags, e o banco deixaria de ser a fonte da pesquisa.

**Escolha do usuário: o 2 (FTS5)**, contra a recomendação do Claude (o 1, pela simplicidade); o 3 contraria o pedido ("integração com o sqlite3 db"). Em qualquer um a pontuação fica em C++ (a escolha do usuário), então o FTS5 serve para **achar as candidatas e as sugestões depressa**, e o C++ decide a ordem.

## O desenho

### O banco: o esquema 3

Só acrescenta, como o 2 (um banco antigo guarda tudo o que tinha):

- **`media`** ganha `title TEXT` (o nome que o app mostra: o do arquivo, ou o título de um link) e `kind TEXT` (`image`, `video`, `gif`, `animated`, para o filtro de tipo, dito pelo conteúdo como na janela de info: `stl::fileinfo::classify()`).
- **`tags`** ganha `uses INTEGER NOT NULL DEFAULT 0`: quantas mídias têm a tag, a contagem das sugestões, mantida por gatilhos (`AFTER INSERT`/`AFTER DELETE` em `media_tags`), para a sugestão não contar a tabela inteira a cada letra.
- **`media_title_fts`**, uma tabela FTS5 de conteúdo externo (`content='media'`, `content_rowid='id'`) sobre o `title`, com `tokenize='trigram'`: acha um pedaço do título em qualquer posição, sem diferenciar maiúsculas. Gatilhos em `media` a mantêm.
- **`tag_name_fts`**, uma tabela FTS5 de conteúdo externo sobre `tags (name, type)`, com `tokenize="unicode61 tokenchars '_'"` e `prefix='2 3'`: a tag `blue_eyes` é um termo só, e `blu*` acha pelo índice de prefixo. O namespace fica na coluna `type`, não no nome.
- **`files_tags`** (ou colunas em `files`): `tags_read INTEGER`, o `modified` do arquivo quando as tags de dentro dele foram lidas, para a importação não reler um arquivo que não mudou.

A feature `fts5` entra no `sqlite3` dos dois `vcpkg.json` (o app e os testes), e o configure (`cmake/`) para se o SQLite achado não tiver o FTS5 (`sqlite3_compileoption_used("ENABLE_FTS5")`, ou um `CREATE VIRTUAL TABLE … USING fts5` num banco em memória), como o `cmake/owlstl.cmake` faz com o BMFF do Exiv2.

### De onde vêm as tags e os títulos

- **Os downloads do IBH**: o caminho de hoje (`DownloadManager::queue()` com um `PostInfo` → `importPost` → `MediaDb::putPost`) grava mídia, URLs e tags. Ele passa a gravar também `title` e `kind`. Cada rota do IBH (intent `MODE` = `download`/`reduce` com `POST_URL`/`POST_SITE`/`POST_ID`, e o `ScriptBridge`) tem um teste que termina com as tags no banco.
- **As tags de dentro dos arquivos** (a importação): o `MediaIndex`, ao percorrer as pastas, lê pelo leitor único as tags dos arquivos cujo `modified` difere do `tags_read` (todos, na primeira vez) e as grava pelo `MediaDb` numa transação por lote. Um arquivo que já tem o post no banco junta as duas fontes, sem repetir (`UNIQUE (media, tag)`). A primeira passada é longa: em lotes pequenos, na thread do índice, e para quando o app sai da tela (`MemoryCare`/`applicationState`).
- **Os títulos**: os arquivos que o `MediaIndex` acha (o nome do arquivo) e os posts (o nome do arquivo baixado). Os nomes das entradas das playlists (títulos de links, que vivem nos `.json` das listas, não no banco) continuam procurados como hoje (`HomeFeed::search`, em memória), e o resultado junta os dois; levá-los ao banco fica para depois.

### A consulta

O texto da barra vira, em C++ (`SearchQuery::parse`, puro e testado), uma lista de termos separados por espaço:

| Escrito | Significa |
|---|---|
| `blue_eyes` | um termo: no título (um pedaço) ou numa tag (exata, sem namespace ou com qualquer um) |
| `creator:fulano` | uma tag desse namespace |
| `-short_hair` | exclui quem tem a tag (nunca vale para o título) |
| `~blonde ~red_hair` | um grupo de "ou": conta como **um** termo, atendido por qualquer uma |
| `blue*` | uma tag que começa assim (no título, o `*` é ignorado) |

As letras são comparadas sem diferenciar maiúsculas (as tags do booru já vêm em minúsculas).

### As candidatas e a pontuação

1. **O banco acha as candidatas** (fora da GUI): pelo título, as mídias cujo `media_title_fts` casa com algum termo (`MATCH`; um termo com menos de 3 letras, que o trigram não indexa, vai por `LIKE`); pelas tags, as mídias que têm alguma das tags dos termos (`media_tags` pelo `id` da tag, e `tag_name_fts` para os `*`). Tira quem tem uma tag excluída. Para em um limite (500, como hoje).
2. **O C++ pontua cada candidata** (`SearchScore`, puro e testado): **a pontuação é quantos termos ela atende**, pelo título ou pelas tags; um grupo `~` vale um ponto se qualquer tag dele casar.
3. **Os grupos e a ordem:** primeiro as que atendem algum termo **pelo título**, depois as que atendem só **pelas tags**; dentro de cada grupo, mais pontos antes, e o menu de ordenação da Home (`HomeFeed::sortBy`: mais novos, mais antigos, aleatório, nome, tamanho, tipo) desempata. Uma mídia aparece uma vez só, no grupo do título se casou pelos dois.
4. **O mínimo de termos** (o antigo "nota mínima" do IBH): tira quem tem menos pontos; o padrão é 1 (todo mundo que atende algum termo aparece, quem atende tudo primeiro).
5. **O filtro de tipo** vai na própria consulta (`media.kind`).

### As sugestões

Para o termo que está sendo digitado (o último, sem o prefixo `-`/`~` e sem o `*` do fim, como no `suggest.ts`): a partir de **2 letras**, **200 ms** depois de parar de digitar, as tags cujo nome começa assim (`tag_name_fts MATCH 'blu*'`), as **10** mais usadas (`tags.uses`), cada uma com o namespace e a contagem. Uma resposta para um termo que já não é o atual é descartada (um número de geração, como no `InfoReader`). Tudo em C++ (`TagSuggestions`, um model para o QML).

### A tela (a Home)

```
🔍 blonde -short_hair ~blue_eyes ~green_eyes        ☆  ⌄
   [Tudo ▾]  [≥ 1 termo ▾]          (a ordem: o menu da Home)
┌───────────────────────────────────────────────┐
│ green_eyes                  character    87   │
│ green_hair                               12   │
└───────────────────────────────────────────────┘
── Pelo título ───────────────────────────────────
── Pelas tags ────────────────────────────────────
```

- A `SearchBox` da Home ganha a lista de sugestões colada embaixo (uma camada flutuante, como manda o `docs/design.md`), com o nome da tag (o `_` mostrado como espaço, como no IBH), o namespace na cor do tipo e a contagem. Um toque troca o termo pela tag, mantém o prefixo (`-`, `~`) e põe um espaço. Arrastar a lista rola, não escolhe (o `HOLD_SLOP` do IBH). Esc e perder o foco fecham.
- Uma linha de filtros sob a barra: tipo e mínimo de termos. A ordem é a do menu de ordenação da Home, que continua no lugar durante a pesquisa.
- ☆ guarda a pesquisa como favorita (o texto, o tipo e o mínimo de termos, não a ordem); ⌄ abre as recentes (15) e as favoritas, e um toque roda de novo. Guardadas num `searches.json` pelo `StateFile` (a regra: toda lista salva passa por ele).
- O resultado é o `search_results_` da `HomeFeed` de hoje (o mesmo `HomeStream` e as mesmas telhas), com um cabeçalho por grupo.
- Os textos em inglês (`qsTr`) e traduzidos no `.ts`.

### As outras barras: a lista da gaveta e o navegador

O mesmo componente de barra com sugestões (o da Home) serve às três; o que muda é o **escopo**, um conjunto de mídias que a barra entrega ao C++:

- **Uma lista da gaveta** (`PlaylistSearch`): o escopo são as entradas da lista (playlist, histórico, online, a lista do aparelho). As listas vivem nos seus `.json`, não no banco, então o C++ pede ao banco, de uma vez, as tags dos caminhos da lista (`media.path IN (…)`, em lotes) e guarda o resultado enquanto a lista não muda; a consulta, a pontuação e as sugestões com contagem saem dessas tags em memória, sem o FTS5. O título continua o nome que a lista mostra. A ordem da lista (ou a do menu de ordenação, por lista) segue valendo para desempatar, como hoje.
- **O navegador de arquivos**: o escopo são os arquivos da pasta aberta, do mesmo jeito (as tags dos caminhos dela, de uma vez). Uma pasta `content://` (a home do Termux, as árvores do SAF) só tem o nome, até o `content://` ganhar leitura (`TODO.md`).
- Em todas, as sugestões só mostram tags que existem no escopo, com a contagem dele; uma pesquisa sem tag nenhuma continua a de hoje, só pelo nome.

### Onde mora cada coisa

- `src/library/database/`: o esquema 3 e as consultas no `MediaDb` (candidatas, sugestões, a importação em lote).
- `src/library/search/` (pasta nova, `owl::library::search`, no `cmake/sourcedirs.cmake` e no `namespaces.dox`): `SearchQuery` (a leitura do texto), `SearchScore` (a pontuação e a ordem), `TagSuggestions` (o model das sugestões), `SavedSearches` (recentes e favoritas).
- `src/library/home/homefeed.{h,cpp}`: `searchFor()` passa a pedir ao banco numa thread e junta o resultado com o dos nomes das playlists.
- `MediaPlayer/HomeScreen.qml` e um componente novo para a lista de sugestões.

## Testes (Qt Test, na nuvem)

- `tst_searchquery`: a leitura (termos, `-`, `~`, `*`, namespaces, espaços repetidos, maiúsculas).
- `tst_searchscore`: a pontuação, os dois grupos, o mínimo de termos, o desempate pela ordem do menu da Home.
- `tst_mediadb`: o esquema 3 sobre um banco do esquema 2 (nada se perde), os gatilhos do FTS5 e do `uses`, as candidatas por título (com menos de 3 letras também) e por tag, as sugestões por prefixo, a importação em lote e o `tags_read`.
- Por rota do IBH: um download com `PostInfo` termina com as tags no banco e achável pela pesquisa.
- `tst_ui_playlistsearch` (pela tela): dentro de uma playlist, a sugestão conta só as mídias dela, e um `-tag` tira uma entrada da lista filtrada.
- `tst_ui_homesearch` (pela tela): digitar `blu`, ver a sugestão, tocar nela, ver o termo trocado e o resultado; um `-tag` que tira um resultado; o grupo do título antes do das tags.

## Decisões menores (do Claude, na revisão do design)

- **Tags com pontuação no nome** (`dy.jpeg_(gmmarady)_(artist)`, comum nos boorus): o `tag_name_fts` aceita a pontuação ASCII como parte do termo (`tokenchars`), e a consulta vai entre aspas e só na coluna do nome, para o FTS5 não a quebrar nem a ler como operador.
- **Um arquivo que sumiu:** a linha dele fica no banco (as tags valem de novo se ele voltar), mas a pesquisa só mostra o que existe; o `MediaIndex` casa os arquivos pelo caminho. A corrigir na construção: o `putPost` hoje apaga o `path` de uma linha que a passada do índice criou para o mesmo arquivo.
- **O filtro de tipo:** o `classify()` não tem gif, animado nem áudio; o `kind` guardado distingue `image`, `gif`, `animated` (WebP/APNG animados), `video` e `audio`, e o filtro mapeia como a barra do IBH ("animado" inclui vídeo e gif).
- **A versão do esquema:** este desenho e a branch `feat/tags` podem os dois querer um esquema novo do `media.db`; o primeiro a chegar à `main` fica com o 3 e o outro vira o 4 (o `migrate()` sobe uma versão por vez). A importação das tags de dentro dos arquivos é a última fase e usa o leitor da `feat/tags` quando ele estiver na `main` (até lá, o `readTags()` de `src/library/post/tagfile.h`).

## O que fica para quem constrói

- Os nomes exatos dos gatilhos, dos índices e das funções do `MediaDb`; o tamanho do lote da importação.
- Como o `kind` é calculado para os arquivos que o `MediaIndex` já tinha (na mesma passada da importação).
- O limite de candidatas por grupo e o que fazer quando ele corta (hoje: os primeiros 500).
- As cores dos namespaces nas sugestões (do tema: `docs/design.md` e o `Config`).

## Depende de

- **O leitor único de tags** (`feat/tags`): o formato que ele lê, com os namespaces, e o teste de ida e volta com o `writeTags`. Esta pesquisa só começa a importar as tags de dentro dos arquivos depois que ele estiver na `main`.
