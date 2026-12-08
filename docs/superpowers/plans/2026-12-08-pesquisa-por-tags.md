# A pesquisa por título e tags no media.db: plano de implementação

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** As barras de pesquisa (Home, lista da gaveta, navegador) acham mídias pelo título e pelas tags no `media.db`, com sugestões de tag, operadores do Image Board Helper e a pontuação por termos atendidos.

**Architecture:** O `media.db` ganha o esquema 3 (FTS5 para títulos e nomes de tag, contagem de uso por gatilhos, títulos e tipos das mídias). Um núcleo puro em C++ (`owl::library::search`) lê a consulta, pontua e ordena as candidatas que o banco devolve; um serviço numa thread de trabalho liga isso à `HomeFeed`, à `PlaylistSearch` e ao `FileBrowser`. O QML só mostra a lista de sugestões e os filtros.

**Tech Stack:** C++23, Qt 6.12.1 (Quick, Qt Test), SQLite do vcpkg com a feature `fts5`, CMake/Ninja, clang 23.

**Spec:** `docs/superpowers/specs/2026-12-08-pesquisa-por-tags-design.md` (leia antes de cada tarefa; este plano argumenta a partir dele).

## Global Constraints

- O `CLAUDE.md` da raiz, `src/CLAUDE.md` e `tests/CLAUDE.md` valem em toda tarefa: C++ no estilo Google (`clang-format --dry-run --Werror` limpo), Javadoc, namespace da pasta (`owl::<categoria>::<subcategoria>`, referências a outra categoria começam por `owl::`), nenhum `reinterpret_cast`, nenhum `new`/`malloc` cru, nada gravado em disco na thread da GUI.
- QML fortemente tipado: tipos para o QML são `Q_GADGET` + `QML_VALUE_TYPE` com `Q_PROPERTY … FINAL`, nada de `var`, funções anotadas, a categoria compiler do qmllint limpa (o juiz é `gh workflow run build-apk.yml --ref <branch> -f lint_only=true`).
- Todo QML importa `QtQuick.Controls.Material`, nunca o `QtQuick.Controls` sozinho.
- Textos em inglês (`qsTr`/`tr`), traduzidos em `i18n/qtmediaplayer_pt_BR.ts` (`lupdate … -no-obsolete`, traduzir, `lrelease` com "0 unfinished").
- **Testes só na nuvem:** empurre a branch e rode `gh workflow run tests.yml --ref <branch>`; leia o passo Run (`grep -E "tests passed|tests failed|<teste>"`). Nunca compile ou rode testes no celular.
- Pasta nova `src/library/search/`: em `cmake/sourcedirs.cmake`, com página `owl::library::search` em `docs/api/namespaces.dox`; nenhum header repete o nome de outro.
- Mutex novo: `owl::core::Mutex` com `OWL_GUARDED_BY` (o `MediaDb` continua com o seu `QMutex` de hoje).
- Todo commit que muda o app sobe o patch do `VERSION` no mesmo commit; `docs/file-index.md` ganha os arquivos novos.
- Números do spec: sugestões a partir de **2** letras, **200 ms** depois de parar de digitar, no máximo **10**; candidatas até **500**; recentes **15**; o trigram não indexa termos com menos de **3** letras.
- O namespace de uma tag é a coluna `tags.type`, o nome do booru é `tags.name` (como o `putPost` grava hoje: `creator`, `series`, `character`, `meta`, `rating`, e `""` para as gerais).
- A ordem é o menu da Home (`HomeFeed::sortBy`); a pesquisa não tem ordem própria e as pesquisas salvas não guardam ordem.

## Review Focus

1. **Digitar depressa:** uma resposta (sugestões ou resultado) de um texto que já não é o da barra é descartada, nunca pisca na tela. Testes na Tarefa 8 (`aStaleAnswerIsDropped`) e na Tarefa 7.
2. **O que o usuário digita não quebra o `MATCH` do FTS5:** aspas, `OR`, `AND`, `NEAR`, `(`, `)` e `*` no meio da palavra são texto, não operadores. Teste na Tarefa 5 (`operatorsInTextAreLiteral`).
3. **Um termo curto no título** (`go`, 2 letras, que o trigram não indexa) ainda acha pelo `LIKE`. Teste na Tarefa 5 (`shortTermMatchesTitle`).
4. **Uma consulta só de exclusões** (`-short_hair`) ou só de espaços não procura nada e não dá erro: a lista volta ao normal. Teste na Tarefa 4 (`onlyExclusionsIsNoSearch`) e na Tarefa 7.
5. **A primeira importação interrompida** (o app sai da tela no meio) recomeça na passada seguinte sem reler o que já leu (`files.tags_read`). Teste na Tarefa 13 (`importResumesWhereItStopped`).

---

### Task 1: O SQLite com FTS5

**Files:**
- Modify: `vcpkg.json`, `tests/vcpkg.json` (`sqlite3` com `"features": ["fts5"]`)
- Create: `cmake/sqlitefts5.cmake` (o configure para sem FTS5)
- Modify: `CMakeLists.txt`, `tests/CMakeLists.txt` (incluem o `cmake/sqlitefts5.cmake` depois do `find_package(unofficial-sqlite3)`)
- Test: `tests/tst_mediadb.cpp`

**Interfaces:**
- Produces: a garantia de que todo alvo que linka `unofficial::sqlite3::sqlite3` tem o FTS5.

- [ ] **Step 1: O teste**

```cpp
// The SQLite built in has FTS5: the search's indexes need it.
void sqliteHasFts5() { QVERIFY(sqlite3_compileoption_used("ENABLE_FTS5")); }
```

- [ ] **Step 2: `cmake/sqlitefts5.cmake`**: um `try_run` (ou `check_c_source_runs`) contra `unofficial::sqlite3::sqlite3` que roda `CREATE VIRTUAL TABLE t USING fts5(x)` num banco `:memory:`; falhou, `FATAL_ERROR` "vcpkg's sqlite3 has no fts5: add the feature in vcpkg.json", como o `cmake/owlstl.cmake` faz com o BMFF do Exiv2. Num cross-compile (Android), onde o `try_run` não roda, procure `SQLITE_ENABLE_FTS5` no `sqlite3-vcpkg-config.h`/`sqlite3.h` do pacote e confie no teste.
- [ ] **Step 3: As features nos dois `vcpkg.json`.**
- [ ] **Step 4: Empurre e rode os Tests.** Esperado: `mediadb … Passed`, e o SQLite recompilado uma vez (Configure mais longo).
- [ ] **Step 5: Commit** ("O SQLite com FTS5 (0.0.N)").

### Task 2: O esquema 3

**Files:**
- Modify: `src/library/database/mediadb.cpp` (`kSchema3`, `migrate()` de 2 para 3), `src/library/database/mediadb.h` (comentário do esquema)
- Test: `tests/tst_mediadb.cpp`

**Interfaces:**
- Produces (SQL, lido pelas Tarefas 3 e 4):
  - `media.title TEXT`, `media.kind TEXT` (`image`, `gif`, `animated`, `video`, `audio`).
  - `tags.uses INTEGER NOT NULL DEFAULT 0`, mantido por gatilhos `AFTER INSERT`/`AFTER DELETE ON media_tags`.
  - `files.tags_read INTEGER` (o `modified` do arquivo na última leitura das tags; nulo = nunca lido).
  - `media_title_fts`: `fts5(title, content='media', content_rowid='id', tokenize='trigram')`, mantido por gatilhos em `media`.
  - `tag_name_fts`: `fts5(name, content='tags', content_rowid='id', tokenize="unicode61 tokenchars '_-.:()!?''&+/'", prefix='2 3')`, mantido por gatilhos em `tags`.
  - Depois de criar: `uses` recalculado das linhas que existem, e `INSERT INTO <fts>(<fts>) VALUES('rebuild')` nas duas.
  - `PRAGMA user_version = 3`, tudo numa transação.

- [ ] **Step 1: Os testes**: `schema2Migrates` (um banco criado com o `kSchema` + `kSchema2` e um post com duas tags abre como 3, sem perder o post, com `uses = 1` nas duas tags); `usesFollowsLinks` (apagar a mídia baixa `uses` para 0); `titleFtsFindsAPiece` (`media.title = "fotos_praia_2024.jpg"`, `MATCH '"praia"'` acha); `tagFtsFindsByPrefix` (`blue_eyes`, `MATCH 'name : "blu"*'` acha); `tagWithPunctuationIsOneTerm` (`dy.jpeg_(gmmarady)_(artist)` achada pelo nome inteiro entre aspas).
- [ ] **Step 2: `kSchema3` e o passo em `migrate()`** (o `versionOf` decide; o 2→3 só roda quando a versão é 2).
- [ ] **Step 3: Empurre, Tests.** Esperado: os cinco casos passam.
- [ ] **Step 4: Commit.**

### Task 3: O que grava no banco

**Files:**
- Modify: `src/library/database/mediadb.{h,cpp}`, `src/library/database/mediaindex.cpp` (o `run()` passa o título e o tipo)
- Test: `tests/tst_mediadb.cpp`

**Interfaces:**
- Consumes: o esquema 3 (Tarefa 2).
- Produces:
  - `MediaDb::KeptFile` ganha `QString title; QString kind;`; `putFiles()` cria ou atualiza a linha de `media` (pelo `path`) com `title` e `kind`, além de `files`.
  - `bool MediaDb::putFileTags(const QString& path, qint64 modified, const QList<owl::library::post::PostTag>& tags)`: as tags de dentro do arquivo, sem repetir as que o post já deu (`INSERT OR IGNORE`), e `files.tags_read = modified`. Nunca da thread da GUI.
  - `std::optional<qint64> MediaDb::tagsReadAt(const QString& path) const`.
  - O `putPost()` grava `title` (o nome do arquivo) e `kind`, e **não apaga o `path`** de uma linha que o índice criou para o mesmo arquivo (o bug que a revisão achou).

- [ ] **Step 1: Os testes**: `walkedFilesAreSearchable` (`putFiles` de um arquivo cria a linha em `media` com o título); `postKeepsTheWalkedPath` (`putFiles` e depois `putPost` do mesmo caminho: uma linha só, `path` intacto, as tags do post nela); `fileTagsJoinThePost` (um post com `blonde` e `putFileTags` com `blonde` e `smile`: duas tags na mídia, `uses` de `blonde` = 1); `tagsReadAtIsTheModified`.
- [ ] **Step 2: A implementação** (transação por lote, como o `putFiles` de hoje).
- [ ] **Step 3: Empurre, Tests.**
- [ ] **Step 4: Commit.**

### Task 4: A leitura da consulta

**Files:**
- Create: `src/library/search/searchquery.{h,cpp}`; a pasta em `cmake/sourcedirs.cmake`, `CMakeLists.txt`, `docs/api/namespaces.dox`
- Test: `tests/tst_searchquery.cpp` (`add_qt_test(searchquery …)`)

**Interfaces:**
- Produces (`namespace owl::library::search`):
  - `struct Term { QString ns; QString name; bool prefix = false; };` (o `*` do fim tirado e `prefix` ligado; minúsculas).
  - `struct SearchQuery { QList<Term> plain; QList<Term> excluded; QList<Term> anyOf; bool isSearch() const; int termCount() const; };` (`anyOf`, os `~`, conta como **um** termo; `isSearch()` é falso sem termo positivo).
  - `SearchQuery SearchQuery::parse(const QString& text);`
  - `struct Typed { QString word; QString prefix; };` e `Typed typedWord(const QString& text);` (o termo sendo digitado: o último, sem `-`/`~` e sem o `*` do fim, como o `word()` do `suggest.ts`); `QString replaceTypedWord(const QString& text, const QString& tag);` (troca o termo pela tag, mantém o prefixo, põe um espaço).

- [ ] **Step 1: Os testes**: `plainTerms` (`blonde blue_eyes`); `exclusion` (`-short_hair`); `orGroupIsOneTerm` (`~a ~b c`: `termCount() == 2`); `namespace` (`creator:fulano` → `ns == "creator"`); `trailingStarIsPrefix`; `caseIsFolded` (`Blue_Eyes` → `blue_eyes`); `onlyExclusionsIsNoSearch` (`-short_hair` e `"   "`: `isSearch()` falso); `typedWordKeepsPrefix` (`blonde ~blu` → word `blu`, prefix `~`); `replaceTypedWord` (`blonde ~blu` + `blue_eyes` → `blonde ~blue_eyes `).
- [ ] **Step 2: A implementação.**
- [ ] **Step 3: Empurre, Tests. Step 4: Commit.**

### Task 5: O que o banco devolve

**Files:**
- Modify: `src/library/database/mediadb.{h,cpp}`
- Test: `tests/tst_mediadb.cpp`

**Interfaces:**
- Consumes: `owl::library::search::SearchQuery` (Tarefa 4: só os termos já lidos).
- Produces:
  - `struct MediaDb::Candidate { qint64 id; QString path; QString title; QString kind; qint64 modified; qint64 size; QList<owl::library::post::PostTag> tags; bool byTitle; }`.
  - `QList<Candidate> MediaDb::candidates(const owl::library::search::SearchQuery& query, const QString& kind, int limit) const`: pelo título (`media_title_fts MATCH`, ou `LIKE` para um termo com menos de 3 letras) **ou** por alguma tag positiva (exata, ou por prefixo num termo `*`), sem quem tem uma tag excluída, só arquivos que existem (`files` tem o caminho), filtrado por `kind` (vazio = todos; `animated` inclui `video` e `gif`), até `limit`. `byTitle` diz se casou pelo título.
  - `struct MediaDb::TagUse { QString name; QString ns; int uses; }` e `QList<TagUse> MediaDb::suggestions(const QString& prefix, int limit) const` (por `uses`, decrescente).
  - `QHash<QString, QList<owl::library::post::PostTag>> MediaDb::tagsOf(const QStringList& paths) const` (em lotes de 500 caminhos).
  - Todo texto do usuário vai ao `MATCH` entre aspas duplas, com as aspas de dentro dobradas.

- [ ] **Step 1: Os testes**: `candidatesByTitleAndTag`; `excludedTagRemoves`; `shortTermMatchesTitle` (`go` acha `go_pro_clip.mp4`); `operatorsInTextAreLiteral` (as consultas `OR`, `"`, `a NEAR b` e `x*y` não falham e acham o título que as contém); `kindFilters`; `suggestionsByUses` (`blu` → `blue_eyes` antes de `blue_sky`, no máximo 10); `tagsOfManyPaths` (1200 caminhos, três lotes).
- [ ] **Step 2: A implementação.**
- [ ] **Step 3: Empurre, Tests.**
- [ ] **Step 4: Commit.**

### Task 6: A pontuação e a ordem

**Files:**
- Create: `src/library/search/searchscore.{h,cpp}`
- Test: `tests/tst_searchscore.cpp`

**Interfaces:**
- Consumes: `SearchQuery` (Tarefa 4), `MediaDb::Candidate` (Tarefa 5).
- Produces:
  - `struct Scored { owl::library::database::MediaDb::Candidate candidate; int points; bool byTitle; };`
  - `int pointsOf(const MediaDb::Candidate& c, const SearchQuery& q);` (quantos termos atende, pelo título ou pelas tags; um grupo `~` vale um ponto se alguma tag dele casar).
  - `QList<Scored> ranked(QList<MediaDb::Candidate> candidates, const SearchQuery& q, int minTerms, const std::function<bool(const MediaDb::Candidate&, const MediaDb::Candidate&)>& tiebreak);` (grupo do título primeiro, depois só tags; mais pontos antes; `tiebreak` desempata; tira quem tem menos que `minTerms`).

- [ ] **Step 1: Os testes**: `pointsCountTerms` (3 de 4 termos = 3); `orGroupCountsOnce`; `titleGroupFirst` (uma de 1 ponto pelo título vem antes de uma de 3 pelas tags); `morePointsFirst`; `tiebreakDecidesEquals`; `minTermsFilters`.
- [ ] **Step 2: A implementação. Step 3: Empurre, Tests. Step 4: Commit.**

### Task 7: A pesquisa da Home no banco

**Files:**
- Create: `src/library/search/searchservice.{h,cpp}`
- Modify: `src/library/home/homefeed.{h,cpp}` (`searchFor`, a ordem do menu como desempate), `MediaPlayer/HomeScreen.qml` (o cabeçalho de cada grupo)
- Test: `tests/tst_homefeed.cpp`

**Interfaces:**
- Consumes: Tarefas 4–6.
- Produces:
  - `class SearchService : public QObject` com `void search(const QString& text, const QString& kind, int minTerms)` (numa `QThreadPool::globalInstance()`, a resposta postada de volta com um número de geração, como o `owl::media::info::InfoReader`) e o sinal `found(const QList<owl::library::search::Scored>& results)`.
  - `HomeFeed` ganha `Q_PROPERTY(int titleMatches READ titleMatches NOTIFY searchResultsChanged FINAL)` (quantos do resultado casaram pelo título: o QML põe os dois cabeçalhos), `Q_PROPERTY(QString searchKind …)` e `Q_PROPERTY(int minTerms …)`.
  - O resultado continua a juntar os nomes das playlists como hoje (`HomeFeed::search`, em memória), depois dos do banco, sem repetir.

- [ ] **Step 1: Os testes**: `searchFindsByTag` (um banco de teste com um post `blonde`; `searchFor("blonde")` traz a mídia); `titleBeforeTags`; `staleSearchIsDropped` (duas pesquisas seguidas: fica o resultado da segunda); `onlyExclusionsKeepsTheFeed`; `sortMenuBreaksTies`.
- [ ] **Step 2: A implementação. Step 3: Empurre, Tests. Step 4: Commit.**

### Task 8: As sugestões

**Files:**
- Create: `src/library/search/tagsuggestions.{h,cpp}`
- Test: `tests/tst_tagsuggestions.cpp`

**Interfaces:**
- Consumes: `MediaDb::suggestions`, `MediaDb::tagsOf` (Tarefa 5), `typedWord`/`replaceTypedWord` (Tarefa 4).
- Produces:
  - `struct TagHint { Q_GADGET QML_VALUE_TYPE(tagHint) … QString name; QString ns; int uses; }` (o `name` como o booru escreve; o QML mostra o `_` como espaço).
  - `class TagSuggestions : public QObject` (`QML_ELEMENT`): `Q_PROPERTY(QString text …)`, `Q_PROPERTY(QList<owl::library::search::TagHint> hints … FINAL)`, `Q_PROPERTY(QStringList scope …)` (vazio = o banco inteiro; senão os caminhos do escopo, contados em memória), `Q_INVOKABLE QString pick(int index) const` (o texto novo da barra).
  - Menos de 2 letras no termo: `hints` vazio; no máximo 10; a consulta fora da GUI, com número de geração.

- [ ] **Step 1: Os testes**: `twoLettersAtLeast`; `atMostTen`; `scopedCountsOnlyTheScope` (duas listas, `blue_eyes` em 1 de 3 caminhos: `uses == 1`); `aStaleAnswerIsDropped`; `pickReplacesTheWord`.
- [ ] **Step 2: A implementação. Step 3: Empurre, Tests. Step 4: Commit.**

### Task 9: As outras barras: a lista e o navegador

**Files:**
- Modify: `src/library/playlist/playlistsearch.{h,cpp}` (`filterAcceptsRow`), `src/storage/filebrowser.{h,cpp}` (`setSearch`)
- Create: `src/library/search/tagscope.{h,cpp}`
- Test: `tests/tst_playlistsearch.cpp`, `tests/tst_filebrowser.cpp`

**Interfaces:**
- Consumes: Tarefas 4–6.
- Produces: `class TagScope` (`void setPaths(const QStringList& paths)` pede `MediaDb::tagsOf` fora da GUI e guarda até a lista mudar; `bool matches(const QString& path, const QString& title, const SearchQuery& q, int minTerms) const`). A `PlaylistSearch` e o `FileBrowser` usam o `TagScope` quando `SearchQuery::isSearch()` e a consulta tem tag ou operador; senão, o filtro de hoje pelo nome.

- [ ] **Step 1: Os testes**: `playlistFiltersByTag`; `playlistExcludes`; `plainTextStaysByName` (sem tag, o comportamento de hoje); `browserFiltersByTag`; `contentFolderStaysByName`.
- [ ] **Step 2: A implementação. Step 3: Empurre, Tests. Step 4: Commit.**

### Task 10: A lista de sugestões e os filtros na tela

**Files:**
- Create: `MediaPlayer/TagSuggestionList.qml` (camada flutuante sob a `SearchBox`, regra de `docs/design.md`)
- Modify: `MediaPlayer/HomeScreen.qml`, `MediaPlayer/PlaylistInfo.qml`, `MediaPlayer/FileBrowserPanel.qml`, `MediaPlayer/CMakeLists.txt`, `i18n/qtmediaplayer_pt_BR.ts`
- Test: `tests/tst_ui_homesearch.cpp`, `tests/tst_ui_playlistsearch.cpp`

**Interfaces:**
- Consumes: `TagSuggestions` (Tarefa 8), as propriedades da `HomeFeed` (Tarefa 7).
- Produces: `TagSuggestionList { required property TagSuggestions suggestions; signal picked(text: string) }`, com `objectName`s `tagHint-<i>` para os testes; o `Timer` de 200 ms no QML (o ritmo é UI; a decisão é do C++). A linha de filtros da Home: tipo (`Tudo`, imagem, vídeo, gif, animado) e mínimo de termos (`objectName` `searchKind`, `searchMinTerms`).
- O nome com o `_` como espaço, o namespace na cor do tipo (tokens novos do tema, nomes à escolha do construtor), a contagem à direita; arrastar a lista rola, não escolhe.

- [x] **Step 1: Os testes de tela**: digitar `blu`, ver `tagHint-0` com `blue eyes`, tocar, a barra vira `blue_eyes ` e o resultado aparece; um `-tag` tira um resultado; o cabeçalho do título antes do das tags; dentro de uma playlist, a contagem é a da lista.
- [x] **Step 2: A implementação; `lupdate`, traduzir, `lrelease`.**
- [x] **Step 3: Empurre, Tests e o lint do QML.**
- [x] **Step 4: Commit.**

### Task 11: As pesquisas recentes e favoritas

**Files:**
- Create: `src/library/search/savedsearches.{h,cpp}` (`searches.json` pelo `StateFile`)
- Modify: `MediaPlayer/HomeScreen.qml` (☆ e ⌄)
- Test: `tests/tst_savedsearches.cpp`, `tests/tst_ui_homesearch.cpp`

**Interfaces:**
- Produces: `struct SavedSearch { Q_GADGET QML_VALUE_TYPE(savedSearch) QString text; QString kind; int minTerms; }`; `class SavedSearches` (`QML_ELEMENT`): `recent` (até 15, a mais nova primeiro, sem repetir), `favorites`, `Q_INVOKABLE void ran(savedSearch)`, `Q_INVOKABLE void toggleFavorite(savedSearch)`, `Q_INVOKABLE bool isFavorite(savedSearch) const`. Uma pesquisa vazia (`!SearchQuery::isSearch()` e sem filtros) não é guardada.

- [x] **Step 1: Os testes**: `recentKeepsFifteen`; `sameSearchMovesUp`; `favoriteSurvivesRestart` (outro `SavedSearches` lê o mesmo arquivo); tela: ☆ marca, ⌄ mostra e um toque roda de novo.
- [x] **Step 2: A implementação. Step 3: Empurre, Tests. Step 4: Commit.** (0.0.69: o ☆ fica ao lado do campo, aceso numa favorita e apagado com a barra vazia; o ⌄ é um chip com o ícone do histórico no fim da linha dos filtros, só com alguma pesquisa guardada, com as favoritas e depois as recentes, cada uma com os filtros dela. A pesquisa entra nas recentes no Enter, ao escolher uma mídia do resultado e ao fechar a busca. O `SavedSearches` guarda também a pesquisa da barra, `current`, e diz se ela pode ser guardada e se é favorita, para o QML só mostrar.)

### Task 12: Todo download do IBH no banco

**Files:**
- Modify (se os testes acharem falta): `src/jobs/downloadmanager.cpp`, `src/library/post/postimport.cpp`, `src/connection/bridge/scriptbridge.cpp`
- Test: `tests/tst_downloadmanager.cpp`, `tests/tst_postimport.cpp`

**Interfaces:**
- Consumes: `MediaDb::putPost` com título e tipo (Tarefa 3), `MediaDb::candidates` (Tarefa 5).

- [x] **Step 1: Os testes, uma rota cada**: o intent (`MODE` = `download` com `POST_URL`/`POST_SITE`/`POST_ID`), o `reduce` e o `ScriptBridge` terminam com o post e as tags no banco e achável por `candidates()` (os downloads com o curl/yt-dlp de stub dos testes de hoje).
- [x] **Step 2: Corrigir o que faltar. Step 3: Empurre, Tests. Step 4: Commit.** (0.0.70: as três rotas já gravavam o post, mas o `candidates()` só acha mídia com linha em `files`, e um download só a ganhava quando o índice percorria a pasta, nunca numa pasta escolhida pelo usuário; o `putPost` passou a gravá-la. O `movePath` não tinha quem o chamasse: a cópia 1080p que toma o lugar do original, um renomear ou um recortar deixavam o post no caminho velho. O `MediaLists::relocateAll` o chama agora pelo `MediaDb::moveLater` (uma thread do banco, em ordem), e ele move também uma pasta inteira, o título e a linha de `files`. O `ScriptBridge` lê o post pelo `DownloadManager::queueScriptPost`, o mesmo código que o teste usa.)

### Task 13: A importação das tags de dentro dos arquivos

**Files:**
- Modify: `src/library/database/mediaindex.{h,cpp}`
- Test: `tests/tst_mediaindex.cpp`

**Interfaces:**
- Consumes: `MediaDb::putFileTags`/`tagsReadAt` (Tarefa 3); o leitor único do owl-stl, já nesta branch (a `feat/tags`, juntada em 2026-12-08): `stl::fileinfo::readTags(std::string_view location) -> std::optional<stl::fileinfo::TagData>` (`packages/owl-stl/include/stl/fileinfo/tags.h`; o caminho em bytes, `QFile::encodeName`), cada `stl::fileinfo::Tag{ns, name}` vira um `PostTag` (`ns` → `tags.type`, `""` para as gerais; `name` → `tags.name`). E o `main()` chama `stl::fileinfo::setUpXmp()` antes de criar qualquer thread (o Exiv2 não inicializa o XMP de forma segura entre threads; o app e o owl-stl hoje o fazem cada um no seu `call_once`). O `tst_mediaindex` passa a linkar `owl-stl::fileinfo`.
- Produces: depois de cada passada, na thread do índice, os arquivos cujo `modified` difere do `tagsReadAt()` (todos na primeira vez) lidos em lotes de 50, cada lote numa transação; para entre os lotes quando `stop_` ou o app sai da tela (`Qt::ApplicationState` diferente de ativo, lido por um `std::atomic<bool>` que a thread da GUI atualiza).

- [x] **Step 1: Os testes**: `importsEmbeddedTags` (um arquivo gravado pelo `writeTags` com `creator:fulano` e `blue_eyes`: depois da passada, `candidates("blue_eyes")` o acha); `skipsUnchangedFiles`; `importResumesWhereItStopped` (parar no meio: a passada seguinte lê só os que faltaram).
- [x] **Step 2: A implementação. Step 3: Empurre, Tests. Step 4: Commit.** (0.0.71: o leitor entra no `MediaIndex` como um ponteiro de função (`TagReader`), e o do app é o `embeddedTags()` (`src/library/database/embeddedtags.{h,cpp}`), o único que chama o `readTags` do owl-stl: assim só o `tst_mediaindex` linka o `owl-stl::fileinfo` (e o FFmpeg dele), e os outros testes que compilam o índice continuam sem ele. O `MediaDb::putFileTags` ganhou a versão em lote (uma transação por lote de 50). A importação roda depois do `changed()`, para a Home não esperar por ela, e avisa no fim pelo sinal `tagsRead()`. O app fora da tela é o `setForeground(false)`, seguido do `applicationStateChanged` (o estado inicial não é lido: sem janela ele é inativo); de volta à tela, uma importação que parou continua sozinha, sem esperar outra passada. O `main()` chama o `setUpXmp()` antes de tudo.)

### Fechamento

- [ ] `docs/file-index.md`, `docs/api/namespaces.dox` (`owl::library::search`), o `TODO.md` (o que ficou para depois: a janela de tags, o índice) e o `done.md`.
- [ ] O Build APK completo na branch (o Android compila o FTS5 e tudo) e o X11 verdes antes de passar à `main`.
