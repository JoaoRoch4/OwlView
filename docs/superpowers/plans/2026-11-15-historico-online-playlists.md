# Histórico, Online e playlists de verdade — plano de implementação

> **Para agentes:** SUB-SKILL OBRIGATÓRIA: use superpowers:subagent-driven-development (recomendado) ou superpowers:executing-plans para implementar este plano tarefa a tarefa. Os passos usam checkbox (`- [ ]`).

**Objetivo:** o que se toca vai sozinho para um Histórico e (se for link) para um 🌐 Online. As playlists só recebem o que se adiciona por um **+** que pergunta em qual. Uma playlist pode ser fechada sem se perder, e ser exportada ou importada como `.m3u8`.

**Arquitetura:** cada lista é um sistema próprio, com classe e arquivo próprios:
- `HistoryList` → `history.json`
- `OnlineList` → `online.json`
- `PlaylistLibrary`/`PlaylistModel` → `playlists.json`
- `SnapshotQueue` → `queue.json`

Elas só compartilham duas interfaces sem dados: `MediaList` (o que a gaveta mostra) e `PlayQueue : MediaList` (o que o player toca).

Um objeto de composição, `MediaLists`, é o único que conhece todas. Ele não inclui `playersession.h`: o `Main.qml` repassa os sinais do `PlayerSession` para ele por `Connections`. O "adicionar" (`PlaylistAdder`) e o `.m3u8` (`m3u::`) são peças separadas.

**Tecnologia:** C++23, Qt 6.12 (Quick, Qt Test), reflect-cpp, `StateFile`, Java (Android SAF).

**Spec:** `docs/superpowers/specs/2026-11-15-historico-online-playlists-design.md`. Leia junto com este plano.

## Restrições globais

- Estilo Google (`.clang-format` do projeto; o hook formata o que é editado). Nenhum `reinterpret_cast`; casts de API C por `std::bit_cast`.
- Todo `src/<name>.cpp` cujo header tem `Q_OBJECT` termina com `#include "moc_<name>.cpp"  // IWYU pragma: keep`.
- QML fortemente tipado:
  - todo `Q_PROPERTY` é `FINAL`;
  - o C++ entrega `Q_GADGET` + `QML_VALUE_TYPE(lowerCase)` + `QML_STRUCTURED_VALUE`, ou um `QList` deles, com `operator==` defaulted;
  - enums de QML começam com maiúscula, e um parâmetro enum de invokable é nomeado com a classe;
  - no QML: nenhuma propriedade `var`, toda função anotada, nenhum parâmetro default, nenhum `for…of`, `pragma ComponentBehavior: Bound` onde for preciso;
  - a categoria compiler do `qmllint` fica limpa.
- QML só para UI e I/O: toda decisão fica em C++.
- Nunca gravar em disco nem fazer `fsync` na thread da GUI: toda lista salva passa pelo `StateFile`. A leitura e a escrita de `content://` acontecem numa thread de trabalho.
- Teste primeiro. Um `tests/tst_<name>.cpp` por peça, registrado com `add_qt_test(<name> <fontes do app…>)` em `tests/CMakeLists.txt`. Nada de raw string literals num `tst_*.cpp`.
- **Os testes rodam na nuvem** (escolha do usuário: no celular é lento e esquenta):
  - `gh workflow run tests.yml --ref feat/historico-playlists`
  - `gh run watch $(gh run list --workflow tests.yml --branch feat/historico-playlists -L1 --json databaseId -q '.[0].databaseId')`

  Nenhuma tarefa roda testes no celular.
- Todo arquivo `.cpp`/`.h` novo do app entra na lista de fontes do `CMakeLists.txt` da raiz (ao lado de `src/playlistlibrary.h/.cpp`). Todo QML novo entra no `MediaPlayer/CMakeLists.txt` (`QML_FILES`).
- Os textos da interface são em inglês com `qsTr()`/`tr()`, como o resto do app. Os nomes visíveis são "History" e "Online" (com 🌐).
- Os commits seguem a convenção do repositório (`Área: o que mudou`), com as duas linhas de atribuição da sessão. Fazem `git add` só dos caminhos da tarefa: nunca `-a` nem `add .`.
- O Git deste ambiente não tem identidade. Faça cada commit com `git -c user.name="João Rocha" -c user.email="131301406+JoaoRoch4@users.noreply.github.com" commit …`.

## Foco da revisão

As cinco situações mais prováveis de dar problema, que nenhum teste óbvio cobriria. Cada uma ganhou um teste na tarefa dona do código:

1. **Atualizar por cima dos dados reais.** O `playlists.json` antigo tem `shown`/`playing` como inteiros e nenhum `id`/`open`; o `positions.json` tem posições. Nada pode se perder, o Histórico é semeado uma vez só, e reabrir não duplica nada. Coberto na Tarefa 6 (`tst_seedlists`) e na Tarefa 10.
2. **Um arquivo renomeado ou apagado que só está no Histórico, no Online ou na fila.** O item segue o novo nome, e a posição do "Continue watching" não some. Coberto na Tarefa 7 (`tst_medialists`).
3. **Tocar um item do Histórico.** O registro sobe esse item para o topo, mas a fila congelada não pode pular nem repetir no "próximo". Coberto na Tarefa 5 (`tst_snapshotqueue::historyReorderLeavesQueue`).
4. **A mesma URL duas vezes**, com query string (`?id=1&t=2`), vira uma entrada só (chave `PositionBook::keyOf`). Coberto na Tarefa 3.
5. **Importar um `.m3u8` que não é playlist** (stream HLS, vazio, com BOM, com CRLF, com caminho relativo): ele é recusado com motivo ou lido certo, e nunca trava. Coberto na Tarefa 14.

---

### Task 0: worktree

**Arquivos:** nenhum.

- [ ] **Passo 1: crie o worktree a partir da `origin/main` mais nova.** O checkout principal tem mudanças de outras sessões sem commit: não mexa nele.

```bash
cd ~/projects/QtMediaPlayer
git fetch origin
git worktree add -b feat/historico-playlists .claude/worktrees/historico-playlists origin/main
cd .claude/worktrees/historico-playlists
git cherry-pick eac4fed <commit deste plano>   # o design e o plano, que estão só no main local
```

O hash do plano sai de `git log main --oneline -1 -- docs/superpowers/plans/2026-11-15-historico-online-playlists.md`. Esperado: `git log --oneline -3` mostra os dois commits de docs sobre `05bc55c` (ou sobre algo mais novo).

- [ ] **Passo 2: confirme que a nuvem roda os testes nesta branch, antes de mudar código.**
  - `git push -u origin feat/historico-playlists`
  - depois, o comando de testes das Restrições globais.

  Esperado: `Tests` termina verde.

Todas as tarefas seguintes trabalham dentro desse worktree.

---

## Fase 1: as peças neutras (nada muda para o usuário)

### Task 1: `mediaentry` — o que descreve uma mídia, fora do `PlaylistModel`

**Arquivos:**
- Criar: `src/mediaentry.h`, `src/mediaentry.cpp`
- Modificar: `src/playlistmodel.h/.cpp` (o `Entry`, o `entryFor`, o `nameOf`, o `isAt` e o `factsChanged` passam a usar `media::`), e todo arquivo que chama `PlaylistModel::nameOf`/`isAt`: `fileactions.cpp`, `homefeed.cpp`, `imageinfo.cpp`, `linkresolver.cpp`, `mediainfo.cpp`, `playersession.cpp`, `positionbook.cpp`, `reducemanager.cpp`, `scenepreview.cpp`, `seekpreview.cpp`, `thumbservice.cpp`. A lista completa vem de `grep -rn "PlaylistModel::nameOf\|PlaylistModel::isAt" src`.
- Modificar: `tests/CMakeLists.txt`, onde `mediaentry.h/.cpp` entra em `PLAYLIST_SOURCES` e em todo `add_qt_test` que compila um desses arquivos.
- Teste: `tests/tst_mediaentry.cpp`

**Interfaces:**
- Produz (`src/mediaentry.h`, `namespace media`):
  - `QString nameOf(const QUrl& source)`: o código atual de `PlaylistModel::nameOf`.
  - `bool isAt(const QUrl& source, const QString& path)`: o código atual de `PlaylistModel::isAt`.
  - `bool isLink(const QUrl& source)`: verdadeiro para qualquer esquema que não seja `file` nem `content`, e que não seja vazio.
  - `QString keyOf(const QUrl& source)`: `source.toString(QUrl::FullyEncoded)`. O `PositionBook::keyOf` passa a chamá-la.
  - `struct Entry`: os campos do `PlaylistModel::Entry` de hoje (`source`, `name`, `kind`, `ext`, `movie`, `duration_ms = -1`, `title`, `aspect = 0`).
  - `Entry entryFor(const QUrl& source, qint64 duration_ms = -1, const QString& title = QString(), double aspect = 0)`: o corpo atual de `PlaylistModel::entryFor`, consultas ao `ThumbService` incluídas.
  - `bool learnFacts(Entry& entry)`: o corpo de uma linha do `PlaylistModel::factsChanged`. Devolve se `aspect` ou `duration_ms` mudou.
  - `QVariant roleData(const Entry& entry, int role)`: o `switch` do `PlaylistModel::data`. Os números de papel vêm de `MediaList` (Tarefa 2). Nesta tarefa, use os do `PlaylistModel`; a Tarefa 2 só troca o tipo.

- [ ] **Passo 1: escreva o teste que falha (`tests/tst_mediaentry.cpp`, `add_qt_test(mediaentry ${PLAYLIST_SOURCES})`).**

```cpp
void nameOfDecodesContentIds() {
  QCOMPARE(media::nameOf(QUrl("content://x/document/primary%3AMovies%2Fclip.mp4")),
           QStringLiteral("clip.mp4"));
}
void isAtIsNotAPrefixMatch() {
  QVERIFY(media::isAt(QUrl::fromLocalFile("/m/Movies/a.mp4"), "/m/Movies"));
  QVERIFY(!media::isAt(QUrl::fromLocalFile("/m/Movies2/a.mp4"), "/m/Movies"));
}
void linksAreNeitherFilesNorContent() {
  QVERIFY(media::isLink(QUrl("https://x.test/v.mp4?id=1")));
  QVERIFY(media::isLink(QUrl("rtsp://cam/1")));
  QVERIFY(!media::isLink(QUrl::fromLocalFile("/m/a.mp4")));
  QVERIFY(!media::isLink(QUrl("content://x/document/1")));
}
void aLinkWearsMp4AndAudioIsNoMovie() {
  QCOMPARE(media::entryFor(QUrl("https://www.youtube.com/watch?v=x")).ext, "mp4");
  QVERIFY(!media::entryFor(QUrl::fromLocalFile("/m/song.flac")).movie);
}
```

- [ ] **Passo 2: implemente o `src/mediaentry.h/.cpp` e troque os usos** (`PlaylistModel::nameOf` → `media::nameOf`, e o mesmo com `isAt`, `entryFor`, `Entry`). O `PlaylistModel::nameOf`/`isAt` deixam de existir.

- [ ] **Passo 3: rode os testes na nuvem.** Esperado: `mediaentry` passa, e todos os testes que já existiam continuam verdes.

- [ ] **Passo 4: commit.** `git add src/mediaentry.* src/<os tocados> tests/tst_mediaentry.cpp tests/CMakeLists.txt CMakeLists.txt`, mensagem `mediaentry: what describes a medium, out of PlaylistModel`.

### Task 2: as interfaces `MediaList` e `PlayQueue`, e o `PlaylistModel` implementando-as

**Arquivos:**
- Criar: `src/medialist.h/.cpp`, `src/playqueue.h/.cpp`
- Modificar: `src/playlistmodel.h/.cpp`, `src/playlistsearch.h/.cpp` (filtra uma `MediaList`; o papel `playlistRow` vira `listRow`), `src/playersession.h/.cpp` (segue uma `PlayQueue*`), `src/fileactions.h/.cpp` (`MediaList*` no lugar de `PlaylistModel*`), `MediaPlayer/PlaylistInfo.qml` (`playlistRow` → `listRow`), `tests/CMakeLists.txt`
- Teste: `tests/tst_playlistsearch.cpp` (novo); `tests/tst_playlistmodel.cpp` continua passando.

**Interfaces:**
- Produz `class MediaList : public QAbstractListModel`. É abstrata, com `Q_OBJECT`, `QML_ELEMENT` e `QML_UNCREATABLE("Made by the app.")`. Confira na documentação do Qt 6.12 que um tipo abstrato pode ser registrado assim. Ele precisa poder ser nomeado em `required property MediaList list`, e por isso não pode ser `QML_ANONYMOUS`.
  - Papéis: `enum Role { kSourceRole = Qt::UserRole + 1, kNameRole, kIsMovieRole, kThumbnailRole, kDurationRole, kAspectRole, kExtRole, kKindRole, kIsLinkRole }`, com os nomes `source`, `name`, `isMovie`, `thumbnail`, `duration`, `aspect`, `ext`, `kind` e `isLink`. Quem implementa é `QHash<int, QByteArray> roleNames() const final`, na base.
  - Propriedades (todas `FINAL`):
    - `count` (NOTIFY `countChanged`);
    - `title` (READ only, NOTIFY `titleChanged`);
    - `reorderable`, `clearable` e `addable` (CONSTANT).
  - Virtuais puros:
    - `count()`, `title()`, `reorderable()`, `clearable()`, `addable()`;
    - `Q_INVOKABLE QUrl source(int row) const`, `Q_INVOKABLE QString name(int row) const`;
    - `int indexOf(const QUrl&) const`, `QList<QUrl> sources() const`;
    - `int relocate(const QUrl& from, const QUrl& to)`, `void removeAt(const QUrl& url)`;
    - `Q_INVOKABLE void remove(int row)`, `Q_INVOKABLE void clear()`, `Q_INVOKABLE void move(int from, int to)`. Nas listas que não são `reorderable`, o `move` é vazio.
- Produz `class PlayQueue : public MediaList`. Também é abstrata e `QML_UNCREATABLE`.
  - Propriedade: `currentIndex` (READ, NOTIFY `currentIndexChanged`, `FINAL`).
  - Sinal: `currentRemoved()`.
  - Virtuais puros:
    - `setCurrentIndex(int)`, `nextIndex()`, `previousIndex()`, `resumeIndex()`;
    - `setShuffle(bool)`, `setLoop(bool)`;
    - `insertNext(const QList<QUrl>& sources)`: logo depois do atual;
    - `describe(const QUrl&, const QString& title, qint64 duration_ms, const QUrl& image)`.
- O `PlaylistModel : public PlayQueue`. As propriedades `count`, `title` e `currentIndex` saem dele, porque já estão na base, e os papéis vêm da base. As propriedades `shuffle` e `loop` saem do `Q_PROPERTY`, mas os setters ficam. As capacidades são `reorderable`, `clearable` e `addable`, as três `true`. O `setTitle` continua como método C++.
- O `PlayerSession`:
  - `PlaylistModel* playlist_` vira `QPointer<PlayQueue> queue_`;
  - a propriedade `playlist` vira `Q_PROPERTY(PlayQueue* queue READ queue NOTIFY queueChanged FINAL)`;
  - o resto do comportamento não muda nesta tarefa: ele continua seguindo `library_->playing()`.

- [ ] **Passo 1: escreva o teste que falha (`tests/tst_playlistsearch.cpp`, `add_qt_test(playlistsearch ${PLAYLIST_SOURCES} ${APP_SRC}/medialist.h ${APP_SRC}/medialist.cpp ${APP_SRC}/playqueue.h ${APP_SRC}/playqueue.cpp ${APP_SRC}/playlistsearch.h ${APP_SRC}/playlistsearch.cpp)`).** Some esses quatro arquivos também ao `PLAYLIST_SOURCES`.

```cpp
void filtersAnyMediaListByName() {
  PlaylistModel list;
  list.append({media("Alpha.mp4"), media("beta.mp4"), media("Gamma.mp4")});
  PlaylistSearch search;
  search.setList(&list);                       // MediaList*, not PlaylistModel*
  search.setText(QStringLiteral("A"));
  QCOMPARE(search.rowCount(), 3);              // any case
  search.setText(QStringLiteral("bet"));
  QCOMPARE(search.rowCount(), 1);
  QCOMPARE(search.data(search.index(0, 0), PlaylistSearch::kListRowRole).toInt(), 1);
}
void aPlaylistIsAPlayQueue() {
  PlaylistModel list;
  QVERIFY(qobject_cast<PlayQueue*>(static_cast<MediaList*>(&list)));
  QVERIFY(list.reorderable() && list.clearable() && list.addable());
  QCOMPARE(list.roleNames().value(MediaList::kIsLinkRole), QByteArray("isLink"));
}
```

- [ ] **Passo 2: implemente.** O `PlaylistSearch` troca `setPlaylist(PlaylistModel*)` por `Q_PROPERTY(MediaList* list READ list WRITE setList NOTIFY listChanged FINAL)`, e `kPlaylistRowRole` por `kListRowRole` (nome `listRow`). No `PlaylistInfo.qml`, troque `playlist: root.playlist` do `PlaylistSearch` por `list: root.playlist`, e todo `playlistRow` dos delegates por `listRow`. O `FileActions::actionsFor`/`run` passam a receber `MediaList*`. Para o "next" de linha, eles usam `qobject_cast<PlayQueue*>` e o `currentIndex`.

- [ ] **Passo 3: rode os testes na nuvem e o lint do QML** (`gh workflow run build-apk.yml --ref feat/historico-playlists -f lint_only=true`). Esperado: tudo verde, e o `all_qmllint` sem aviso novo.

- [ ] **Passo 4: commit.** Mensagem `Lists: MediaList and PlayQueue, the seams the drawer and the player use`.

---

## Fase 2: o Histórico, o Online e a fila

### Task 3: `HistoryList`

**Arquivos:**
- Criar: `src/seendata.h` (os dados das duas listas automáticas), `src/historylist.h/.cpp`
- Modificar: `tests/CMakeLists.txt`, e o `CMakeLists.txt` da raiz.
- Teste: `tests/tst_historylist.cpp`

**Interfaces:**
- `src/seendata.h`:

```cpp
struct SavedSeen {
  std::string source;
  int64_t seen_at = 0;               // s since 1970
  std::optional<std::string> title;  // a link's
  int64_t duration = -1;
  std::optional<double> aspect;
};
struct SavedSeenList {
  int version = 1;
  std::vector<SavedSeen> entries;    // newest first
};
```

- `class HistoryList : public MediaList` (`QML_ELEMENT`, `QML_UNCREATABLE`):
  - `explicit HistoryList(QObject* parent = nullptr)` lê o `history.json` (`StateFile`, `rfl::DefaultIfMissing`, `setAside()` se estiver ilegível).
  - `static constexpr int kLimit = 500;`
  - `void record(const QUrl& source, const QString& title)` põe o item no topo, com `seen_at` igual a agora (o relógio pode ser trocado por `setClockForTesting(std::function<qint64()>)`, como no `PositionBook`). Se a mesma `media::keyOf` já estava na lista, a entrada antiga sai e o título antigo fica quando `title` vem vazio. Acima de `kLimit`, o mais antigo sai.
  - `void describe(const QUrl&, const QString& title, qint64 duration_ms, const QUrl& image)`.
  - `bool hadFile() const`: se o `history.json` existia quando a lista foi lida (para a semeadura da Tarefa 6).
  - `void seed(const QList<SavedSeen>& entries)`: só quando a lista está vazia.
  - `void flush()`: chama `state_.flushAndWait()`. Ele existe só para os testes e para a semeadura.
  - Capacidades: `reorderable` falso, `clearable` verdadeiro, `addable` falso. O `title()` é `tr("History")`.
  - O `data()` usa `media::roleData`, e o `kIsLinkRole` é `media::isLink(source)`. A lista ouve `ThumbService::factsChanged` com `media::learnFacts`.

- [ ] **Passo 1: escreva o teste que falha (`tests/tst_historylist.cpp`).** Ele usa `QStandardPaths::setTestModeEnabled(true)`, e o `init()` limpa o `AppDataLocation`, como em `tst_playlistlibrary`. Registre com `add_qt_test(historylist ${PLAYLIST_SOURCES} ${APP_SRC}/seendata.h ${APP_SRC}/historylist.h ${APP_SRC}/historylist.cpp)`.

```cpp
void newestFirstWithoutRepeats() {
  HistoryList h;
  h.record(media("a.mp4"), {}); h.record(media("b.mp4"), {}); h.record(media("a.mp4"), {});
  QCOMPARE(h.count(), 2);
  QCOMPARE(h.source(0), media("a.mp4"));
  QCOMPARE(h.source(1), media("b.mp4"));
}
void aQueryStringIsTheSameLink() {
  HistoryList h;
  h.record(QUrl("https://x.test/v.mp4?id=1&t=2"), "rule34 1");
  h.record(QUrl("https://x.test/v.mp4?id=1&t=2"), {});
  QCOMPARE(h.count(), 1);
  QCOMPARE(h.name(0), QStringLiteral("rule34 1"));    // the title stays
  QVERIFY(h.data(h.index(0), MediaList::kIsLinkRole).toBool());
}
void dropsTheOldestPastTheLimit() {
  HistoryList h;
  for (int i = 0; i <= HistoryList::kLimit; ++i)
    h.record(QUrl::fromLocalFile(QStringLiteral("/m/%1.mp4").arg(i)), {});
  QCOMPARE(h.count(), HistoryList::kLimit);
  QCOMPARE(h.indexOf(QUrl::fromLocalFile(QStringLiteral("/m/0.mp4"))), -1);
}
void followsRenamesAndRemovals() {
  HistoryList h;
  h.record(QUrl::fromLocalFile("/m/Movies/a.mp4"), {});
  QCOMPARE(h.relocate(QUrl::fromLocalFile("/m/Movies"), QUrl::fromLocalFile("/m/Films")), 1);
  QCOMPARE(h.source(0), QUrl::fromLocalFile("/m/Films/a.mp4"));
  h.removeAt(QUrl::fromLocalFile("/m/Films"));
  QCOMPARE(h.count(), 0);
}
void savesAndReadsBack() {
  { HistoryList h; h.record(media("a.mp4"), {}); h.record(QUrl("https://x.test/v"), "T"); h.flush(); }
  HistoryList again;
  QVERIFY(again.hadFile());
  QCOMPARE(again.count(), 2);
  QCOMPARE(again.name(0), QStringLiteral("T"));
}
void clearEmptiesIt() { HistoryList h; h.record(media("a.mp4"), {}); h.clear(); QCOMPARE(h.count(), 0); }
```

- [ ] **Passo 2: implemente o `HistoryList`** com o seu próprio `QList<media::Entry>` e um `QList<qint64>` de `seen_at`. Ele não herda nem inclui nada do `PlaylistModel`.

- [ ] **Passo 3: rode os testes na nuvem.** Esperado: `historylist` verde.

- [ ] **Passo 4: commit.** Mensagem `History: what played, newest first, in history.json`.

### Task 4: `OnlineList`

**Arquivos:**
- Criar: `src/onlinelist.h/.cpp`
- Modificar: `tests/CMakeLists.txt`, e o `CMakeLists.txt` da raiz.
- Teste: `tests/tst_onlinelist.cpp`

**Interfaces:**
- `class OnlineList : public MediaList` tem a mesma superfície do `HistoryList`, sem `kLimit`.
  - O arquivo é `online.json` (`SavedSeenList`).
  - O `record()` ignora tudo o que não for `media::isLink`.
  - O `clear()` é vazio: `clearable` é falso. `reorderable` e `addable` também são falsos.
  - O `title()` é `tr("Online")`. A QML põe o 🌐.
  - O código parecido com o do `HistoryList` (pôr no topo, sem repetir) é **repetido** aqui. Nenhuma base com estado, nenhuma inclusão de `historylist.h` (pedido do usuário).

- [ ] **Passo 1: escreva o teste que falha.**

```cpp
void keepsOnlyLinks() {
  OnlineList o;
  o.record(media("a.mp4"), {});
  o.record(QUrl("https://x.test/v.mp4"), "rule34 7");
  QCOMPARE(o.count(), 1);
  QCOMPARE(o.name(0), QStringLiteral("rule34 7"));
}
void hasNoLimit() {
  OnlineList o;
  for (int i = 0; i < 600; ++i) o.record(QUrl("https://x.test/" + QString::number(i)), {});
  QCOMPARE(o.count(), 600);
}
void clearDoesNothing() { OnlineList o; o.record(QUrl("https://x.test/v"), {}); o.clear(); QCOMPARE(o.count(), 1); }
void describeNamesALink() {
  OnlineList o; o.record(QUrl("https://www.youtube.com/watch?v=x"), {});
  o.describe(QUrl("https://www.youtube.com/watch?v=x"), "A talk", 600'000, {});
  QCOMPARE(o.name(0), QStringLiteral("A talk"));
  QCOMPARE(o.data(o.index(0), MediaList::kDurationRole).toLongLong(), 600'000);
}
```

- [ ] **Passo 2: implemente.** **Passo 3: rode os testes na nuvem**; esperado verde. **Passo 4: commit**, com a mensagem `Online: the links watched, kept for good in online.json`.

### Task 5: `SnapshotQueue`

**Arquivos:**
- Criar: `src/snapshotqueue.h/.cpp`
- Modificar: `src/playlistdata.h` (`SavedQueue`), `tests/CMakeLists.txt`, e o `CMakeLists.txt` da raiz.
- Teste: `tests/tst_snapshotqueue.cpp`

**Interfaces:**
- `struct SavedQueue` em `src/playlistdata.h`:

```cpp
struct SavedQueue {
  int version = 1;
  std::string playlist;            // a playlist's id; empty: entries below
  int current = -1;
  std::vector<SavedEntry> entries;
};
```

- `class SnapshotQueue : public PlayQueue` (`QML_ELEMENT`, `QML_UNCREATABLE`):
  - `SnapshotQueue(const QList<QUrl>& sources, int current, QObject* parent = nullptr)`.
  - `void fill(const QList<QUrl>& sources)`: troca as entradas pelas de `sources` e mantém o atual pela fonte. Se o atual não estiver em `sources`, ele fica em primeiro, e o resto vem depois.
  - `SavedQueue snapshot() const` e `void restore(const SavedQueue&)` (o `playlist` fica vazio).
  - `title()` é `tr("Up next")`. As capacidades `reorderable`, `clearable` e `addable` são falsas, e o `move` é vazio. O `remove(row)` funciona e emite `currentRemoved` quando a linha removida é a atual, como no `PlaylistModel`.
  - O `nextIndex`/`previousIndex` seguem a mesma regra do `PlaylistModel`: shuffle sorteia outro; loop dá a volta; senão -1. A regra é **reescrita** aqui, com 6 linhas, sem compartilhar código com o `PlaylistModel`.
  - `insertNext(sources)` entra logo depois do atual.
  - `describe` troca o título e a duração da entrada.

- [ ] **Passo 1: escreva o teste que falha.**

```cpp
void nextAndPreviousStayInIt() {
  SnapshotQueue q({media("a"), media("b"), media("c")}, 1);
  QCOMPARE(q.nextIndex(), 2);
  QCOMPARE(q.previousIndex(), 0);
  q.setCurrentIndex(2); QCOMPARE(q.nextIndex(), -1);
  q.setLoop(true);      QCOMPARE(q.nextIndex(), 0);
}
void fillKeepsTheCurrent() {
  SnapshotQueue q({media("ep2.mp4")}, 0);
  q.fill({media("ep1.mp4"), media("ep2.mp4"), media("ep3.mp4")});
  QCOMPARE(q.currentIndex(), 1);
  QCOMPARE(q.source(q.nextIndex()), media("ep3.mp4"));
}
void fillWithoutTheCurrentPutsItFirst() {
  SnapshotQueue q({media("x.mp4")}, 0);
  q.fill({media("a.mp4"), media("b.mp4")});
  QCOMPARE(q.source(0), media("x.mp4")); QCOMPARE(q.count(), 3);
}
void historyReorderLeavesQueue() {        // Foco da revisão 3
  HistoryList h;
  for (const char* n : {"c", "b", "a"}) h.record(media(n), {});   // a, b, c
  SnapshotQueue q(h.sources(), 1);                                 // b
  h.record(media("b"), {});                                        // b, a, c
  QCOMPARE(q.source(q.nextIndex()), media("c"));
}
void removingTheCurrentSaysSo() {
  SnapshotQueue q({media("a"), media("b")}, 0);
  QSignalSpy gone(&q, &PlayQueue::currentRemoved);
  q.remove(0);
  QCOMPARE(gone.count(), 1); QCOMPARE(q.currentIndex(), 0); QCOMPARE(q.source(0), media("b"));
}
void savesAndRestores() {
  SnapshotQueue q({media("a"), media("b")}, 1);
  SnapshotQueue r({}, -1); r.restore(q.snapshot());
  QCOMPARE(r.count(), 2); QCOMPARE(r.currentIndex(), 1);
}
```

O teste compila também `historylist.*` e `seendata.h`.

- [ ] **Passo 2: implemente.** **Passo 3: rode os testes na nuvem**; esperado verde. **Passo 4: commit**, com a mensagem `SnapshotQueue: a frozen list to play, saved in queue.json`.

### Task 6: a semeadura (migração) — `seedlists`

**Arquivos:**
- Criar: `src/seedlists.h/.cpp` (funções puras)
- Modificar: `src/positionbook.h/.cpp`, com `qint64 notedAt(const QString& key) const` (o `at` da entrada em segundos, ou 0 quando não há posição).
- Teste: `tests/tst_seedlists.cpp`

**Interfaces:**
- `struct Seeds { QList<SavedSeen> history; QList<SavedSeen> online; };`
- `Seeds seedsFrom(const SavedLibrary& library, const std::function<qint64(const QString& key)>& noted_at)`:
  - Percorre as abas na ordem e, em cada uma, as entradas na ordem, sem repetir pela `media::keyOf`.
  - O `seen_at` de cada entrada é `noted_at(key)`.
  - Uma entrada vai para `online` se for `media::isLink`, e todas vão para `history`. O Histórico fica com no máximo `HistoryList::kLimit`.
  - Ordem: primeiro as que têm `seen_at > 0`, da mais nova para a mais velha; depois as outras, na ordem em que apareceram. É um sort estável.

- [ ] **Passo 1: escreva o teste que falha.**

```cpp
void filesAndLinksSplitNewestFirst() {
  SavedLibrary lib;
  lib.playlists.push_back({.name = "Playlist 1", .entries = {{.source = "file:///m/a.mp4"},
      {.source = "https://x.test/v"}, {.source = "file:///m/b.mp4"}}});
  lib.playlists.push_back({.name = "Playlist 2", .entries = {{.source = "file:///m/a.mp4"}}});
  const QHash<QString, qint64> at{{"file:///m/b.mp4", 200}, {"https://x.test/v", 100}};
  const Seeds s = seedsFrom(lib, [&](const QString& k) { return at.value(k); });
  QCOMPARE(s.history.size(), 3);                         // a only once
  QCOMPARE(s.history[0].source, std::string("file:///m/b.mp4"));
  QCOMPARE(s.history[1].source, std::string("https://x.test/v"));
  QCOMPARE(s.history[2].source, std::string("file:///m/a.mp4"));
  QCOMPARE(s.online.size(), 1);
}
void keepsALinksTitle() {
  SavedLibrary lib;
  lib.playlists.push_back({.entries = {{.source = "https://x.test/v", .title = "T"}}});
  QCOMPARE(*seedsFrom(lib, [](const QString&) { return 0; }).online[0].title, std::string("T"));
}
```

- [ ] **Passo 2: implemente.** **Passo 3: rode os testes na nuvem**; esperado verde. **Passo 4: commit**, com a mensagem `seedlists: today's tabs become History and Online, once`.

### Task 7: `MediaLists`, o objeto de composição

**Arquivos:**
- Criar: `src/medialists.h/.cpp`
- Modificar:
  - `src/playlistlibrary.h/.cpp`: `QList<PlaylistModel*> all() const` e `SavedLibrary savedState() const`. O `shown` e o `playing` deixam de ser lidos e gravados pela biblioteca; ela mantém `setPlaying(int)` só como marca do papel `isPlaying`. Ainda não há id: isso vem na Tarefa 10.
  - `src/homefeed.h/.cpp`: `library` vira `Q_PROPERTY(MediaLists* lists …)`. A busca e o `nameFor` percorrem `lists_->all()`.
  - `tests/tst_homefeed.cpp`: monta um `MediaLists` com uma `PlaylistLibrary`.
- Teste: `tests/tst_medialists.cpp`

**Interfaces:**
- `class MediaLists : public QObject, public QQmlParserStatus` (`QML_ELEMENT`, `Q_INTERFACES(QQmlParserStatus)`):
  - Propriedades (`FINAL`):
    - `PlaylistLibrary* library` (WRITE);
    - `PositionBook* positions` (WRITE);
    - `HistoryList* history` e `OnlineList* online` (CONSTANT, criados e possuídos por ele);
    - `PlayQueue* queue` (WRITE, ligado a `session.queue` no QML);
    - `PlayQueue* savedQueue` (READ, NOTIFY): a fila lida do `queue.json` na partida, ou `nullptr`;
    - `QString shownTab` (NOTIFY `shownChanged`): `"history"`, `"online"` ou o id de uma playlist (até a Tarefa 10, o índice dela como texto). Fica guardado no QSettings, chave `drawer/tab`;
    - `MediaList* shownList` (NOTIFY `shownChanged`).
  - Invokables:
    - `showTab(const QString& tab)`;
    - `record(const QUrl& source, const QString& title)`: vai para `history->record` e `online->record`;
    - `describe(const QUrl&, const QString&, qint64, const QUrl&)`: vai para o `describe` do `history`, do `online` e da `queue`;
    - `relocateAll(const QUrl& from, const QUrl& to)` e `removeAll(const QUrl& url)`: valem para o `history`, o `online`, todas as playlists e a `queue` quando ela for uma `SnapshotQueue`.
  - Métodos C++:
    - `QList<MediaList*> all() const`;
    - `QSet<QUrl> allSources() const`, que inclui as fontes da `queue`;
    - `QString nameFor(const QUrl&) const`.
  - O que ele faz sozinho:
    - Quando uma linha sai de qualquer lista: `positions->forgetAllBut(allSources())`.
    - Quando a `queue` muda ou o atual dela muda: grava o `queue.json` (`StateFile`). Se a fila é uma playlist, grava o índice dela; senão, o `snapshot()`. Também marca o `library->setPlaying()`.
    - No `componentComplete()`, nesta ordem:
      1. semeia o `history` e o `online` com `seedsFrom(library->savedState(), positions->notedAt)` se nenhum dos dois tinha arquivo (`hadFile()`), e chama `flush()` nos dois;
      2. restaura o `savedQueue`. Sem `queue.json`, a fila é a playlist que o `playlists.json` antigo marcava como `playing`, com o `current` dela; isso é a primeira abertura depois da atualização.

- [ ] **Passo 1: escreva o teste que falha (`tests/tst_medialists.cpp`).**

```cpp
void aFileOnlyInHistoryKeepsItsPosition() {     // Foco da revisão 2
  PositionBook positions; PlaylistLibrary library;
  MediaLists lists; lists.setLibrary(&library); lists.setPositions(&positions);
  lists.classBegin(); lists.componentComplete();
  lists.record(media("a.mp4"), {});
  positions.note(PositionBook::keyOf(media("a.mp4")), 60'000, 600'000);
  library.at(0)->append({media("b.mp4")}); library.at(0)->remove(0);   // forgetAllBut runs
  QCOMPARE(positions.at(PositionBook::keyOf(media("a.mp4"))), 60'000);
}
void renamesReachEveryList() {
  PlaylistLibrary library; MediaLists lists; lists.setLibrary(&library);
  lists.classBegin(); lists.componentComplete();
  lists.record(QUrl::fromLocalFile("/m/Movies/a.mp4"), {});
  library.at(0)->append({QUrl::fromLocalFile("/m/Movies/a.mp4")});
  lists.relocateAll(QUrl::fromLocalFile("/m/Movies"), QUrl::fromLocalFile("/m/Films"));
  QCOMPARE(lists.history()->source(0), QUrl::fromLocalFile("/m/Films/a.mp4"));
  QCOMPARE(library.at(0)->source(0), QUrl::fromLocalFile("/m/Films/a.mp4"));
}
void seedsOnceFromOldTabs() {                   // Foco da revisão 1
  writeData("playlists.json", "{\"shown\":0,\"playing\":0,\"playlists\":[{\"name\":\"Playlist 1\","
            "\"current\":0,\"entries\":[{\"source\":\"file:///m/a.mp4\"},{\"source\":\"https://x.test/v\"}]}]}");
  { PlaylistLibrary library; MediaLists lists; lists.setLibrary(&library);
    lists.classBegin(); lists.componentComplete();
    QCOMPARE(lists.history()->count(), 2); QCOMPARE(lists.online()->count(), 1);
    QCOMPARE(library.at(0)->count(), 2); }      // the tab stays
  PlaylistLibrary library; MediaLists lists; lists.setLibrary(&library);
  lists.classBegin(); lists.componentComplete();
  QCOMPARE(lists.history()->count(), 2);        // not twice
}
void recordFeedsBothListsByTheirRules() {
  MediaLists lists; lists.classBegin(); lists.componentComplete();
  lists.record(media("a.mp4"), {}); lists.record(QUrl("https://x.test/v"), {});
  QCOMPARE(lists.history()->count(), 2); QCOMPARE(lists.online()->count(), 1);
}
```

Fontes do teste: `${LIBRARY_SOURCES}` mais `positionbook`, `historylist`, `onlinelist`, `seendata.h`, `snapshotqueue`, `seedlists` e `medialists`.

- [ ] **Passo 2: implemente.** O `MediaLists` inclui `historylist.h`, `onlinelist.h`, `playlistlibrary.h`, `snapshotqueue.h`, `positionbook.h` e `seedlists.h`, mas nunca `playersession.h`.

- [ ] **Passo 3: rode os testes na nuvem.** Esperado: `medialists` e `homefeed` verdes.

- [ ] **Passo 4: commit.** Mensagem `MediaLists: the one place that knows every list`.

### Task 8: a base dos testes de UI (regra do usuário de 2026-11-15)

O usuário pediu que toda adição seja testada no Qt Test **pela tela**: o teste carrega o QML de verdade, toca, arrasta e segura com os eventos do `QTest`, e confere o efeito no model C++ e no que o QML mostra. Nesta tarefa, a base fica pronta e prova a si mesma com um comportamento que já existe. A partir daí, cada tarefa de UI traz seus testes de tela no lugar do "confira no celular".

**Arquivos:**
- Modificar: `tests/CMakeLists.txt`, `.github/workflows/tests.yml` (se o Qt do desktop precisar do módulo `qtmultimedia` em `modules:`), e `tests/CLAUDE.md` (como montar um teste de UI).
- Criar: `tests/ui/uiharness.h/.cpp` e `tests/tst_ui_playlistinfo.cpp`.

**O que decidir dentro da tarefa (investigue primeiro):** como os módulos `MediaPlayer`, `MediaControls` e `Config` e os tipos C++ do `io.qt.filenameprovider` chegam ao executável de teste com as mesmas URIs. Duas opções:
- `add_subdirectory` dos `CMakeLists.txt` dos módulos, se eles não dependerem do alvo `MediaPlayerApp`;
- um `qt_add_qml_module` de teste que lista os mesmos arquivos.

Use stubs só onde entraria o Android ou o hardware. O `ThumbService` já tem stub (`tests/stubs/`). O que depender de Java fica atrás de `#ifdef Q_OS_ANDROID`, que no desktop já não roda. Registre a decisão no ledger como `Ruling:`.

**Interfaces:**
- `class UiHarness` (`tests/ui/uiharness.h`), usada por todo `tst_ui_*.cpp`:
  - `explicit UiHarness(QSize window = {360, 802})`: um `QQuickView` offscreen (`QT_QPA_PLATFORM=offscreen`, como os outros testes) com a cena desse tamanho.
  - `QQuickItem* load(const QString& module, const QString& type, const QVariantMap& properties)`: `QQmlComponent::loadFromModule`, propriedades iniciais incluídas (os `required` também), posto na raiz da cena. Devolve `nullptr` e imprime os erros do componente quando falha.
  - `QQuickItem* find(const QString& objectName) const`: busca recursiva pelos filhos visuais.
  - `void tap(QQuickItem* item)`: `QTest::mouseClick` no centro do item (`item->mapToScene`).
  - `void hold(QQuickItem* item)`: aperta, espera 600 ms com `QTest::qWait` (passa dos 2× em 400 ms do segurar) e solta.
  - `void drag(QQuickItem* item, QPointF by, int steps = 12)`: press no centro, `steps` `mouseMove` até `centro + by` (passando do `QStyleHints::startDragDistance`), e release.
  - `void type(const QString& text)`: `QTest::keyClicks` na janela.
- Os esperas usam `QTRY_COMPARE`/`QTRY_VERIFY`/`QSignalSpy::wait`, e nunca um `qWait` fixo para esperar o resultado. O toque espera 300 ms por um segundo toque, e as animações vão até 1 s, então use o tempo padrão do `QTRY_*` (5 s).
- Os itens que os testes tocam ganham `objectName` no QML: `tile<listRow>`/`line<listRow>` nos delegates da gaveta, `tileAction`/`lineAction` no botão do canto, `lineHandle` na alça ≡, e `headerSort`, `headerBin`, `headerAddFile`, `headerAddFolder` e `headerLoop` no cabeçalho.

- [ ] **Passo 1: escreva o teste que falha (`tests/tst_ui_playlistinfo.cpp`).** Ele carrega o `PlaylistInfo` do módulo `MediaPlayer` com um `PlaylistModel` de 3 itens, uma `PlaylistLibrary`, um `FileActions` e um `ScenePreview` de verdade (ou os stubs que a investigação mostrar necessários). Depois abre a gaveta (`open = true`, ou o que o `SlidingPanel` usar).

```cpp
void tappingATilePassesItsRow() {
  // 3 entries; the drawer open in List view (layout.mode = TileLayout.List)
  QSignalSpy tapped(drawer, SIGNAL(itemTapped(int)));
  ui.tap(ui.find("line1"));
  QTRY_COMPARE(tapped.count(), 1);
  QCOMPARE(tapped.at(0).at(0).toInt(), 1);
}
void draggingTheHandleMovesTheEntry() {          // "mover", pedido do usuário
  const QUrl first = list.source(0);
  QQuickItem* handle = ui.find("line0")->findChild<QQuickItem*>("lineHandle");
  ui.drag(handle, {0, 2.2 * ui.find("line0")->height()});
  QTRY_COMPARE(list.source(2), first);
}
void theCrossRemovesTheEntry() {
  ui.tap(ui.find("line0")->findChild<QQuickItem*>("lineAction"));
  QTRY_COMPARE(list.count(), 2);
}
```

- [ ] **Passo 2: monte a base** (CMake, `UiHarness` e os `objectName` no QML) até o teste compilar e falhar só pelo que falta.
- [ ] **Passo 3: rode os testes na nuvem.** Esperado: os 3 testes de UI e todos os anteriores verdes.
- [ ] **Passo 4: commit.** Mensagem `tests: UI tests drive the real QML with QTest`.

### Task 9: o `PlayerSession` toca filas e avisa o que tocou; a gaveta mostra o Histórico e o Online

**Arquivos:**
- Modificar:
  - `src/playersession.h/.cpp`: sai a `library`, entram as filas;
  - `src/fileactions.cpp`: `session_->playlist()` vira `session_->queue()`, e `addPath` sai;
  - `MediaPlayer/Main.qml`;
  - `MediaPlayer/PlaylistInfo.qml`;
  - `MediaPlayer/PlaylistTabs.qml`;
  - `MediaPlayer/MediaTile.qml` e `MediaPlayer/MediaLine.qml`: o selo 🌐 (`property bool online`).

**Interfaces:**
- O `PlayerSession` perde a propriedade `library` e os métodos `play(int)`, `playPlaylist(int)`, `open()`, `playSource()`, `add()`, `addFolder()` e `addPath()`, além do sinal `folderAdded`. O `addFolder` passa para o `PlaylistAdder` na Tarefa 12. O `forgetRemoved()` também sai: agora é o `MediaLists` que faz isso.
- Ele ganha:
  - `Q_INVOKABLE void playFrom(MediaList* list, int row)`: com um `qobject_cast<PlayQueue*>`, toca a própria fila ao vivo; senão, monta `new SnapshotQueue(list->sources(), row, this)`.
  - `Q_INVOKABLE void playAmong(const QUrl& source, const QList<QUrl>& order)`: monta uma `SnapshotQueue(order, order.indexOf(source))`.
  - `Q_INVOKABLE void playOutside(const QUrl& source, const QString& title, MediaList* links)`:
    - um link (`media::isLink`) monta a fila `[source] + links->sources()` sem `source`;
    - um arquivo local monta `SnapshotQueue({source}, 0)`, toca na hora, e depois `mediaInFolder(pasta do arquivo)` roda no `folder_pool_` e chama `queue->fill(...)` se a fila ainda for a mesma (`QPointer`);
    - qualquer outra coisa toca sozinha.
  - `Q_INVOKABLE void resumeQueue(PlayQueue* queue)`: toca em `queue->resumeIndex()`. Uma fila vazia emite `emptyQueueChosen()`.
  - `Q_INVOKABLE void restoreQueue(PlayQueue* queue)`: segue a fila sem carregar nada. O `resume()` carrega depois.
  - `Q_INVOKABLE bool openLink(const QString& text, MediaList* links)`.
  - Os sinais `played(const QUrl& source, const QString& title)` (emitido no `load()`, para toda entrada carregada), `described(const QUrl&, const QString&, qint64, const QUrl&)` (emitido no `streamResolved`), `sourceMoved(const QUrl& from, const QUrl& to)` e `sourceRemoved(const QUrl& url)`. Os dois últimos saem do `fileMoved`/`fileRemoved`, que agora só cuidam do player e das posições.
- Uma fila feita pelo `PlayerSession` (parent é a sessão) é apagada com `deleteLater` quando outra a substitui. Quando a fila seguida é destruída (`destroyed`), o player para e descarrega, como o `follow(nullptr)` faz hoje.
- O `Main.qml`:
  - instancia `MediaLists { id: lists; library: playlists; positions: session.positions; queue: session.queue }`;
  - um `Connections { target: session }` repassa `onPlayed` → `lists.record`, `onDescribed` → `lists.describe`, `onSourceMoved` → `lists.relocateAll` e `onSourceRemoved` → `lists.removeAll`;
  - no `Component.onCompleted`, chama `session.restoreQueue(lists.savedQueue)` antes de `session.resume()`, e troca `session.open(source)` por `session.playOutside(source, "", lists.online)`;
  - o `OpenWith.onOpened`, os toques da Home, o `fileChosen` do navegador (`playAmong(file, fileBrowser.mediaSources())`; crie `Q_INVOKABLE QList<QUrl> mediaSources() const` no `FileBrowser`, que devolve os arquivos de mídia na ordem mostrada) e o `UrlPopup` seguem a tabela "O que toca em seguida" da spec;
  - o `PlaylistInfo` recebe `list: lists.shownList`.
- O `PlaylistInfo.qml`:
  - `required property PlaylistModel playlist` vira `required property MediaList list`, mais `property url currentSource` (a fonte que toca, vinda de `session.queue`), que marca o item atual: `current: source === root.currentSource`;
  - o cabeçalho mostra ordenar, repetir e adicionar só com `list.reorderable`/`list.addable`, e a lixeira só com `list.clearable`;
  - o botão do canto de cada quadro é **✕** numa playlist e **+** no Histórico e no Online. Nesta tarefa, o **+** ainda não faz nada além de emitir `addTapped(url)`; ele é ligado na Tarefa 12;
  - o selo 🌐 aparece quando `isLink && list === lists.history`. Para a QML não comparar identidade, passe `property bool markLinks` do `Main.qml`;
  - o `itemTapped(row)` vira `session.playFrom(lists.shownList, row)`.
- O `PlaylistTabs.qml`: antes das playlists, dois chips fixos sem ✕, "🕘 History" e "🌐 Online", que chamam `lists.showTab("history"|"online")`. O chip mostrado é `lists.shownTab`.
- O `FileActions::actionsFor(url, row, MediaList* list)`, para um item de lista:
  - "Move to the top" e "Move to the end" só aparecem com `list->reorderable()`;
  - o "remove" se chama `tr("Remove from %1").arg(list->title())`, ou seja, "Remove from History", "Remove from Online" ou "Remove from <playlist>";
  - o "Play next" de uma lista que não é `PlayQueue` (Histórico, Online) chama `session_->addNext(url)`, que entra na fila que toca;
  - quem ainda usa `session.playlist` ou `playlistModel` no QML (`Main.qml`, `FileBrowserPanel` `playingSource`) passa a usar `session.queue`.

- [ ] **Passo 1: escreva os testes de tela que falham (`tests/tst_ui_drawer.cpp`, com a `UiHarness` da Task 8).** Eles carregam o `PlaylistTabs` e o `PlaylistInfo` com um `MediaLists` de verdade (biblioteca com duas playlists; `lists.record` de um arquivo e de um link):

```cpp
void historyAndOnlineComeFirst() {
  QCOMPARE(tabText(0), QStringLiteral("🕘 History"));    // objectName "tab0"…
  QCOMPARE(tabText(1), QStringLiteral("🌐 Online"));
  ui.tap(ui.find("tab1"));
  QTRY_COMPARE(lists.shownTab(), QStringLiteral("online"));
}
void historyMarksLinksAndOffersPlus() {           // lists.showTab("history")
  QTRY_VERIFY(ui.find("tile0"));
  QVERIFY(ui.find("tile0")->findChild<QQuickItem*>("onlineBadge")->isVisible());   // the link, newest
  QVERIFY(!ui.find("tile1")->findChild<QQuickItem*>("onlineBadge")->isVisible());  // the file
  QCOMPARE(ui.find("tile0")->findChild<QQuickItem*>("tileAction")->property("text").toString(), "+");
}
void headerFollowsTheList() {
  QVERIFY(!ui.find("headerSort")->isVisible());     // History
  QVERIFY(ui.find("headerBin")->isVisible());
  lists.showTab("online");
  QTRY_VERIFY(!ui.find("headerBin")->isVisible());
  lists.showTab(library.idAt(0));                   // a playlist (the row as text before Task 10)
  QTRY_VERIFY(ui.find("headerSort")->isVisible());
}
void tappingAHistoryItemPassesItsRow() {
  QSignalSpy tapped(drawer, SIGNAL(itemTapped(int)));
  ui.tap(ui.find("tile1"));
  QTRY_COMPARE(tapped.count(), 1); QCOMPARE(tapped.at(0).at(0).toInt(), 1);
}
```

O `PlayerSession` fica fora dos testes de tela se a Task 8 não trouxer o QtMultimedia. Nesse caso, a ligação `itemTapped → session.playFrom` é garantida pelo build e pelo `qmllint`.

- [ ] **Passo 2: implemente as mudanças de C++ e de QML.**

- [ ] **Passo 3: testes, lint e build na nuvem.**
  - `gh workflow run build-apk.yml --ref feat/historico-playlists -f lint_only=true`. Esperado: `all_qmllint` sem aviso de compiler.
  - Depois, `gh workflow run build-apk.yml --ref feat/historico-playlists`. Esperado: o artifact `MediaPlayerApp-unsigned` gerado.
  - Por fim, os testes na nuvem, verdes.

- [ ] **Passo 4: commit.** Mensagem `Player: plays queues and says what played; History and Online tabs`.

- [ ] **Passo 5 (opcional, se o usuário quiser): instale no celular** com `./buildApk.py --cloud` (confira em `./buildApk.py --usage` como ele escolhe a execução da branch).
  - As abas antigas continuam.
  - O Histórico e o Online aparecem semeados.
  - Um vídeo tocado no navegador entra no Histórico e não entra em playlist nenhuma, e o "próximo" toca o arquivo seguinte da pasta.
  - Um link do Image Board Helper entra no Online e, com 🌐, no Histórico.
  - O "Continue watching" continua igual.

  Anote o resultado no `TODO.md` na Tarefa 16.

---

## Fase 3: playlists de verdade

### Task 10: ids estáveis, fechar sem apagar, nenhuma playlist obrigatória

**Arquivos:**
- Modificar: `src/playlistdata.h`, `src/playlistlibrary.h/.cpp`, `src/medialists.cpp` (o `shownTab` e o `queue.json` passam a usar ids), `MediaPlayer/PlaylistTabs.qml` (só as abertas), `MediaPlayer/HomePlaylists.qml` e `MediaPlayer/HomeScreen.qml`.
- Criar: `src/openplaylists.h/.cpp`, uma `QSortFilterProxyModel` sobre a biblioteca que aceita só `open` e expõe o papel `libraryRow`.
- Teste: `tests/tst_playlistlibrary.cpp` (ampliado)

**Interfaces:**
- O `SavedPlaylist` ganha `std::string id;` (vazio num arquivo antigo, gerado na leitura com `QUuid::createUuid().toString(QUuid::WithoutBraces)`) e `bool open = true;`.
- A `PlaylistLibrary`:
  - Linhas: **todas** as playlists, abertas e salvas.
  - Papéis novos: `kOpenRole` (`"open"`) e `kIdRole` (`"playlistId"`).
  - O `close(row)` passa a pôr `open = false`, e funciona mesmo na última. Nada é apagado e nada para de tocar.
  - `Q_INVOKABLE void reopen(int row)` e `Q_INVOKABLE void remove(int row)`. O `remove` apaga de vez: tira a linha e faz `deleteLater` no modelo. Se ele estava tocando, o `PlayerSession` para pelo `destroyed`, como na Tarefa 9.
  - `Q_INVOKABLE int rowOf(const QString& id) const`, `Q_INVOKABLE QString idAt(int row) const` e `PlaylistModel* byId(const QString& id) const`.
  - `Q_INVOKABLE int create()` continua devolvendo a linha.
  - Um `playlists.json` sem nenhuma playlist **não** ganha mais uma vazia.

- [ ] **Passo 1: escreva os testes que falham** (em `tst_playlistlibrary`; ajuste os testes que esperavam "sempre uma").

```cpp
void closeKeepsIt() {
  PlaylistLibrary l; l.create(); l.at(0)->append({media("a.mp4")});
  QVERIFY(l.close(0));
  QCOMPARE(l.count(), 1); QVERIFY(!l.data(l.index(0), PlaylistLibrary::kOpenRole).toBool());
  l.reopen(0); QVERIFY(l.data(l.index(0), PlaylistLibrary::kOpenRole).toBool());
}
void removeDeletesForGood() {
  PlaylistLibrary l; l.create(); const QString id = l.idAt(0);
  l.remove(0); QCOMPARE(l.count(), 0); QCOMPARE(l.rowOf(id), -1);
}
void anOldFileReadsOpenWithIds() {
  writeData("playlists.json", "{\"shown\":0,\"playing\":0,\"playlists\":[{\"name\":\"P\",\"entries\":[]}]}");
  PlaylistLibrary l;
  QVERIFY(l.data(l.index(0), PlaylistLibrary::kOpenRole).toBool());
  QVERIFY(!l.idAt(0).isEmpty());
}
void idsSurviveARestart() {
  QString id; { PlaylistLibrary l; l.create(); id = l.idAt(0); l.flushForTesting(); }
  PlaylistLibrary again; QCOMPARE(again.idAt(0), id);
}
void noPlaylistIsFine() { PlaylistLibrary l; QCOMPARE(l.count(), 0); }
```

O `flushForTesting()` é novo e chama `state_.flushAndWait()`. Os testes de `tst_medialists`, `tst_homefeed`, `tst_positionbook` e `tst_playlistlibrary` que usavam a playlist que a biblioteca criava sozinha passam a chamar `library.create()` antes.

- [ ] **Passo 2: implemente.**
  - O `PlaylistTabs.qml` usa `OpenPlaylists { library: … }`, e cada aba passa `libraryRow` para `close`/`rename`.
  - Os chips de playlist chamam `lists.showTab(id)`.
  - A seção Playlists da Home lista todas. As salvas aparecem esmaecidas, com o texto "saved", e um toque numa delas chama `reopen(row)` e depois `session.resumeQueue(library.at(row))`.
  - O menu da playlist na Home oferece Rename, Close ou Reopen, e Delete (com confirmação).

- [ ] **Passo 3: os testes de tela (`tst_ui_drawer`, mais casos), escritos antes da QML desta tarefa.**

```cpp
void theCrossClosesTheTabAndKeepsThePlaylist() {
  ui.tap(ui.find("tab2")->findChild<QQuickItem*>("tabClose"));   // the first playlist's ✕
  QTRY_COMPARE(tabCount(), 3);                                   // History, Online, the other
  QCOMPARE(library.count(), 2);
  QVERIFY(!library.data(library.index(0), PlaylistLibrary::kOpenRole).toBool());
}
void aSavedPlaylistReopensFromHome() {             // HomePlaylists loaded alone
  library.close(0);
  QTRY_VERIFY(ui.find("homePlaylist0")->property("saved").toBool());
  ui.tap(ui.find("homePlaylist0"));
  QTRY_VERIFY(library.data(library.index(0), PlaylistLibrary::kOpenRole).toBool());
}
```

- [ ] **Passo 4: rode os testes, o lint e o build na nuvem.** Esperado: tudo verde.

- [ ] **Passo 5: commit.** Mensagem `Playlists: stable ids, closing keeps them, none required`.

### Task 11: o 📂 das playlists salvas na gaveta

**Arquivos:**
- Criar: `MediaPlayer/SavedPlaylists.qml`, um `Popup` no estilo do `SmoothMenu`/`ConfirmDialog` do projeto. Ele lista as linhas com `open == false` (filtro `SavedPlaylists`, a mesma classe `OpenPlaylists` com `Q_PROPERTY(bool open …)` invertida), cada uma com reabrir (toque) e apagar.
- Modificar: `src/openplaylists.h/.cpp` (a propriedade `open`, que diz quais linhas aceitar), `MediaPlayer/PlaylistTabs.qml` (o chip 📂 no fim, visível com uma ou mais salvas) e `MediaPlayer/CMakeLists.txt`.
- Teste: um caso em `tst_playlistlibrary` (ou em `tst_openplaylists`): o filtro com `open: false` lista só as fechadas.

- [ ] **Passo 1: escreva os testes**: `OpenPlaylists f; f.setLibrary(&l); f.setOpen(false);` → com duas playlists e uma fechada, `rowCount() == 1` e `libraryRow` aponta a fechada. E, na tela (`tst_ui_drawer`):

```cpp
void theFolderChipReopensASavedPlaylist() {
  library.close(1);
  QTRY_VERIFY(ui.find("tabSaved")->isVisible());
  ui.tap(ui.find("tabSaved"));
  QTRY_VERIFY(ui.find("savedPlaylist0"));
  ui.tap(ui.find("savedPlaylist0"));
  QTRY_VERIFY(library.data(library.index(1), PlaylistLibrary::kOpenRole).toBool());
  QTRY_COMPARE(lists.shownTab(), library.idAt(1));
}
```
- [ ] **Passo 2: implemente.** **Passo 3: rode os testes e o lint na nuvem.** **Passo 4: commit**, com a mensagem `Drawer: the saved playlists, reopened from 📂`.

### Task 12: `PlaylistAdder` e a janela "Add to…"

**Arquivos:**
- Criar: `src/playlistadder.h/.cpp` e `MediaPlayer/AddToPlaylist.qml`
- Modificar:
  - `src/fileactions.cpp`: o "end" vira `action("add", tr("Add to a playlist…"), "playlist")`, um `ask` novo;
  - `MediaPlayer/ItemActions.qml`: o `ask == "playlist"` emite `addRequested(url)`;
  - `MediaPlayer/FileBrowserPanel.qml`: o **+** de arquivo e de pasta, o ✓ e o aviso vindos do `added`;
  - `MediaPlayer/HomeScreen.qml`: o "Add this folder";
  - `MediaPlayer/PlaylistInfo.qml`: o **+** dos itens e o "Add file"/"Add folder" fixando o alvo;
  - `MediaPlayer/Main.qml` e `MediaPlayer/CMakeLists.txt`.
- Teste: `tests/tst_playlistadder.cpp`

**Interfaces:**
- O `struct PlaylistTarget`:
  - `Q_GADGET`, `QML_VALUE_TYPE(playlistTarget)`, `QML_STRUCTURED_VALUE`;
  - membros `FINAL`: `QString id`, `QString name`, `int count`, `bool open`;
  - `bool operator==(const PlaylistTarget&) const = default`.
- `class PlaylistAdder : public QObject` (`QML_ELEMENT`):
  - Propriedades (`FINAL`):
    - `PlaylistLibrary* library` (WRITE);
    - `QString pinned` (WRITE, NOTIFY): o id para o qual o navegador adiciona sem perguntar. O `PlaylistInfo` o põe ao abrir o navegador pelo "Add file"/"Add folder"; o navegador o limpa ao fechar.
  - `Q_INVOKABLE QList<PlaylistTarget> targets() const`: primeiro as abertas, depois as salvas, cada grupo na ordem da biblioteca.
  - `Q_INVOKABLE bool addOrAsk(const QList<QUrl>& paths)`:
    - adiciona direto e devolve `true` quando há `pinned`, ou quando há exatamente uma playlist;
    - devolve `false` quando a janela precisa perguntar (zero playlists, ou mais de uma).
  - `Q_INVOKABLE void add(const QString& id, const QList<QUrl>& paths)`: cada caminho que é pasta (`FileBrowser::isFolder`) vira `mediaInFolder(...)` num pool próprio, em segundo plano, mantendo a ordem dos caminhos. Depois chama `byId(id)->append(...)` uma vez.
  - `Q_INVOKABLE QString create(const QString& name)`: cria uma playlist aberta com o nome sem espaços nas pontas e devolve o id. Com um nome vazio, devolve `""` e não cria nada.
  - O sinal `added(const QList<QUrl>& paths, const QString& playlistName, int count)`.
- O `AddToPlaylist.qml`:
  - `function ask(paths: list<url>): void` chama `adder.addOrAsk(paths)` e só abre a janela se a resposta for `false`;
  - a janela lista `adder.targets()`, as salvas com "(saved)", e tem "＋ New playlist…" com um campo de nome. Sem nenhuma playlist, mostra só esse campo, já preenchido com "Playlist 1";
  - um toque chama `adder.add(id, paths)`;
  - o aviso "Added to “X”" vem do `added`.

- [ ] **Passo 1: escreva o teste que falha.**

```cpp
void oneTargetAddsWithoutAsking() {
  PlaylistLibrary l; l.create(); PlaylistAdder a; a.setLibrary(&l);
  QSignalSpy added(&a, &PlaylistAdder::added);
  QVERIFY(a.addOrAsk({media("a.mp4")}));
  QVERIFY(added.wait()); QCOMPARE(l.at(0)->count(), 1);
}
void twoTargetsAsk() {
  PlaylistLibrary l; l.create(); l.create(); PlaylistAdder a; a.setLibrary(&l);
  QVERIFY(!a.addOrAsk({media("a.mp4")}));
  QCOMPARE(l.at(0)->count() + l.at(1)->count(), 0);
}
void noTargetAsks() { PlaylistLibrary l; PlaylistAdder a; a.setLibrary(&l); QVERIFY(!a.addOrAsk({media("a.mp4")})); }
void pinnedWins() {
  PlaylistLibrary l; l.create(); l.create(); PlaylistAdder a; a.setLibrary(&l);
  a.setPinned(l.idAt(1)); QVERIFY(a.addOrAsk({media("a.mp4")}));
  QSignalSpy added(&a, &PlaylistAdder::added); QVERIFY(added.wait()); QCOMPARE(l.at(1)->count(), 1);
}
void openFirstThenSaved() {
  PlaylistLibrary l; l.create(); l.create(); l.close(0); PlaylistAdder a; a.setLibrary(&l);
  const auto t = a.targets(); QCOMPARE(t.size(), 2); QVERIFY(t[0].open); QVERIFY(!t[1].open);
}
void aBlankNameCreatesNothing() { PlaylistLibrary l; PlaylistAdder a; a.setLibrary(&l); QCOMPARE(a.create("  "), QString()); QCOMPARE(l.count(), 0); }
void aFolderComesInNameOrder() {
  QTemporaryDir dir;
  for (const char* n : {"ep10.mp4", "ep2.mp4", "notes.txt"}) QFile(dir.filePath(n)).open(QIODevice::WriteOnly);
  PlaylistLibrary l; l.create(); PlaylistAdder a; a.setLibrary(&l);
  QSignalSpy added(&a, &PlaylistAdder::added);
  a.add(l.idAt(0), {QUrl::fromLocalFile(dir.path())});
  QVERIFY(added.wait());
  QCOMPARE(l.at(0)->count(), 2);
  QCOMPARE(l.at(0)->source(0), QUrl::fromLocalFile(dir.filePath("ep2.mp4")));
}
```

Fontes: `${LIBRARY_SOURCES}` mais `foldermedia` e `filebrowser`. Se o `filebrowser` não compilar no host, a pasta é reconhecida por `QFileInfo::isDir`, com `FileBrowser::isFolder` só no Android, atrás de um `#ifdef Q_OS_ANDROID`.

- [ ] **Passo 2: implemente o C++ e a QML.** Ligue o `AddToPlaylist` em todos os pontos da lista **Arquivos** acima.
- [ ] **Passo 3: rode os testes, o lint e o build na nuvem.** Esperado: tudo verde.
- [ ] **Passo 4: commit.** Mensagem `PlaylistAdder: + asks which playlist when there is a choice`.
- [ ] **Passo 5: os testes de tela (`tests/tst_ui_addtoplaylist.cpp`), escritos antes da QML desta tarefa.** Eles carregam o `PlaylistInfo` mostrando o Histórico e o `AddToPlaylist`, com um `PlaylistAdder` de verdade:

```cpp
void plusWithOnePlaylistAddsWithoutAsking() {     // library with 1 playlist
  ui.tap(ui.find("tile0")->findChild<QQuickItem*>("tileAction"));
  QTRY_COMPARE(library.at(0)->count(), 1);
  QVERIFY(!ui.find("addToPlaylist")->isVisible());
}
void plusWithTwoAsksAndAddsWhereTapped() {        // library with 2 playlists
  ui.tap(ui.find("tile0")->findChild<QQuickItem*>("tileAction"));
  QTRY_VERIFY(ui.find("addToPlaylist")->isVisible());
  ui.tap(ui.find("target1"));
  QTRY_COMPARE(library.at(1)->count(), 1);
  QCOMPARE(library.at(0)->count(), 0);
}
void aNewPlaylistFromTheDialog() {
  ui.tap(ui.find("tile0")->findChild<QQuickItem*>("tileAction"));
  ui.tap(ui.find("newPlaylist"));
  ui.tap(ui.find("newPlaylistName")); ui.type(QStringLiteral("Filmes"));
  ui.tap(ui.find("createPlaylist"));
  QTRY_COMPARE(library.count(), 3);
  QCOMPARE(library.at(2)->title(), QStringLiteral("Filmes"));
  QCOMPARE(library.at(2)->count(), 1);
}
void addFileFromAPlaylistPinsIt() {               // a playlist shown; its header's Add file
  ui.tap(ui.find("headerAddFile"));
  QTRY_COMPARE(adder.pinned(), library.idAt(1));
}
```

- [ ] **Passo 6: rode os testes de novo na nuvem.** Esperado: verde.

---

## Fase 4: `.m3u8` e o título do Image Board Helper

### Task 13: `m3u` — escrever e ler

**Arquivos:**
- Criar: `src/m3ufile.h/.cpp` (sem Qt Quick)
- Teste: `tests/tst_m3ufile.cpp`

**Interfaces (`namespace m3u`):**

```cpp
struct Item { QUrl location; QString title; qint64 duration_ms = -1; };
struct Playlist { QString name; QList<Item> items; };
enum class ParseError { kNone, kEmpty, kStream };
struct Parsed { Playlist playlist; ParseError error = ParseError::kNone; };
QByteArray write(const Playlist& playlist);
Parsed parse(const QByteArray& bytes, const QUrl& base);
```

- O `write` gera `#EXTM3U\n#PLAYLIST:<name>\n` e, para cada item, `#EXTINF:<segundos, ou -1>,<título, ou media::nameOf>\n<local>\n`. O local é o `toLocalFile()` de um arquivo; para o resto, o `toString(QUrl::FullyEncoded)`. O fim de linha é `\n` e a codificação é UTF-8, sem BOM.
- O `parse`:
  - ignora BOM, `\r`, linhas vazias e comentários desconhecidos;
  - qualquer linha que comece com `#EXT-X-` dá `kStream`;
  - um local com esquema vira URL; um que começa com `/` vira `fromLocalFile`; um relativo é resolvido contra a pasta de `base` quando `base` é arquivo local, e é descartado quando `base` é `content://`;
  - nenhum item dá `kEmpty`;
  - o nome é o `#PLAYLIST:`; sem ele, é o nome de `base` sem a extensão.

- [ ] **Passo 1: escreva o teste que falha.**

```cpp
void roundTrip() {
  const m3u::Playlist p{"Filmes", {{QUrl::fromLocalFile("/storage/emulated/0/Movies/a b.mp4"), "A", 125'000},
                                   {QUrl("https://x.test/v.mp4?id=1&t=2"), "rule34 12345", -1}}};
  const m3u::Parsed back = m3u::parse(m3u::write(p), QUrl::fromLocalFile("/x/f.m3u8"));
  QCOMPARE(back.error, m3u::ParseError::kNone);
  QCOMPARE(back.playlist.name, QStringLiteral("Filmes"));
  QCOMPARE(back.playlist.items[0].location, p.items[0].location);
  QCOMPARE(back.playlist.items[0].duration_ms, 125'000);
  QCOMPARE(back.playlist.items[1].location, p.items[1].location);   // query intact
  QCOMPARE(back.playlist.items[1].title, QStringLiteral("rule34 12345"));
}
void bomCrlfAndRelativePaths() {
  const QByteArray b = "\xEF\xBB\xBF#EXTM3U\r\n#EXTINF:10,X\r\nsub/c.mp4\r\n";
  const auto r = m3u::parse(b, QUrl::fromLocalFile("/m/list.m3u8"));
  QCOMPARE(r.playlist.items[0].location, QUrl::fromLocalFile("/m/sub/c.mp4"));
  QCOMPARE(r.playlist.name, QStringLiteral("list"));
}
void anHlsStreamIsRefused() {
  QCOMPARE(m3u::parse("#EXTM3U\n#EXT-X-TARGETDURATION:6\nseg1.ts\n", {}).error, m3u::ParseError::kStream);
}
void emptyIsSaid() { QCOMPARE(m3u::parse("#EXTM3U\n", {}).error, m3u::ParseError::kEmpty); }
void relativeUnderContentIsDropped() {
  QCOMPARE(m3u::parse("#EXTM3U\nc.mp4\n", QUrl("content://p/document/1")).error, m3u::ParseError::kEmpty);
}
```

- [ ] **Passo 2: implemente.** **Passo 3: rode os testes na nuvem.** **Passo 4: commit**, com a mensagem `m3u: playlists written and read as .m3u8`.

### Task 14: exportar e importar

**Arquivos:**
- Criar:
  - `android/src/com/example/qtmediaplayer/DocumentPicker.java`, uma activity invisível como o `TreePicker`;
  - `src/playlistfiles.h/.cpp`.
- Modificar:
  - `android/AndroidManifest.xml`: a activity `DocumentPicker` com o mesmo tema e os mesmos atributos do `TreePicker`;
  - `src/playlistlibrary.h/.cpp`: `int importPlaylist(const m3u::Playlist&)`, que devolve a linha;
  - `MediaPlayer/HomePlaylists.qml`: o "Import .m3u8" e o "Export .m3u8" no menu;
  - `MediaPlayer/SavedPlaylists.qml`: o exportar;
  - `MediaPlayer/PlaylistTabs.qml`: segurar uma aba abre um menu com Rename, Export .m3u8 e Close;
  - `MediaPlayer/Main.qml`.
- Teste: `tests/tst_playlistlibrary.cpp`, com o caso `importPlaylist`.

**Interfaces:**
- O `DocumentPicker.java`:
  - Extras: `EXTRA_MODE` (`"create"` ou `"open"`), `EXTRA_NAME` e `EXTRA_REQUEST` (int).
  - `"create"` abre `ACTION_CREATE_DOCUMENT` com o tipo `audio/x-mpegurl` e o título igual ao nome.
  - `"open"` abre `ACTION_OPEN_DOCUMENT` com os tipos `audio/x-mpegurl`, `application/vnd.apple.mpegurl`, `audio/mpegurl` e `application/x-mpegurl` em `EXTRA_MIME_TYPES`, e `*/*` como `type`.
  - O `onActivityResult` chama o nativo `static native void picked(int request, String uri)`, com `uri` nulo quando o usuário cancela.
  - `public static byte[] read(Context, String uri)` e `public static void write(Context, String uri, byte[] data)` usam o `ContentResolver.openInputStream`/`openOutputStream(uri, "wt")`. As exceções sobem.
- O `PlaylistFiles` (`QML_ELEMENT`):
  - `Q_PROPERTY(PlaylistLibrary* library … FINAL)`;
  - `Q_INVOKABLE void exportAt(int row)` e `Q_INVOKABLE void importOne()`;
  - os sinais `exported(const QString& name)`, `imported(int row)` e `failed(const QString& message)`.
  - A escrita (`m3u::write` + `DocumentPicker.write`) e a leitura (`DocumentPicker.read` + `m3u::parse`) rodam num `QThreadPool` próprio, chamando o Java pelo `jni::call` (`src/jnicall.h`), porque a exceção Java importa. O resultado volta à thread da GUI por `QMetaObject::invokeMethod`.
  - O nativo `picked` é registrado como os do `OpenWith`, com `registerNativeMethods` na classe `DocumentPicker`.
  - Fora do Android, `exportAt` grava em `QStandardPaths::writableLocation(MusicLocation) + "/Playlists/<nome>.m3u8"`, e `importOne` emite `failed(tr("Import needs Android's file picker."))`.
  - Mensagens:
    - `kStream`: `tr("This is a video stream, not a playlist.")`;
    - `kEmpty`: `tr("This playlist has nothing in it.")`.
- `PlaylistLibrary::importPlaylist` cria uma playlist **aberta** com o nome dado (com `freeName()` se o nome estiver vazio) e com os itens. O título do `#EXTINF` só é guardado para links (decisão: num arquivo local, o nome do arquivo continua aparecendo).

- [ ] **Passo 1: escreva o teste que falha (`importPlaylist`).** Com `{"Filmes", {arquivo, link "T"}}`, ele deve produzir `count == 1`, a playlist aberta com 2 itens, `name(1) == "T"` e `name(0)` igual ao nome do arquivo.
- [ ] **Passo 2: implemente o Java, o C++ e a QML.**
- [ ] **Passo 3: rode os testes, o lint e o build na nuvem.**
- [ ] **Passo 4: commit.** Mensagem `Playlists: export and import .m3u8 through Android's pickers`.
- [ ] **Passo 5: os testes fora do Android (`tests/tst_playlistfiles.cpp` e um caso de tela).**
  - `exportAt(row)` grava `<MusicLocation>/Playlists/Filmes.m3u8` (no modo de teste do `QStandardPaths`), e o arquivo começa com `#EXTM3U\n#PLAYLIST:Filmes`.
  - `importOne()` emite `failed` com o texto do desktop.
  - Na tela: o "Export .m3u8" do menu de uma playlist da Home chama `exportAt`, e o arquivo aparece.
  - O seletor do Android não é testável fora do celular: o caminho de Java fica para a conferência no celular, se o usuário quiser.

### Task 15: o título que o Image Board Helper manda

**Arquivos:**
- Modificar:
  - `android/src/com/example/qtmediaplayer/PlayerActivity.java`: `opened(String uri, String title)`, com o título vindo de `intent.getStringExtra(Intent.EXTRA_TITLE)`, ou `""`;
  - `src/openwith.h/.cpp`: o sinal `opened(const QUrl& url, const QString& title)`, a assinatura `(Ljava/lang/String;Ljava/lang/String;)V`, e `Q_INVOKABLE static QString startTitle()` lendo o intent de partida;
  - `MediaPlayer/Main.qml`: `onOpened(url, title)` chama `session.playOutside(url, title, lists.online)`, e a partida usa `OpenWith.startTitle()`.

- [ ] **Passo 1: implemente.** Não há teste de host: é JNI.
- [ ] **Passo 2: rode o build na nuvem.**
- [ ] **Passo 3: commit.** Mensagem `Open with: a link keeps the title the Image Board Helper sends`.
- [ ] **Passo 4 (opcional, no celular, se o usuário quiser):** o ▶ Media Player do Image Board Helper num post deve fazer o item aparecer no Online como "rule34 <id>". O caminho C++ do título (`playOutside(url, title, …)` → `played` → `lists.record`) é coberto por um caso em `tst_medialists`: `record(link, "rule34 7")` dá `online()->name(0) == "rule34 7"`.

---

### Task 16: documentação e fechamento

**Arquivos:**
- Modificar:
  - `src/CLAUDE.md`: no "núcleo", a linha do `PlaylistLibrary` vira as listas, as interfaces e o `MediaLists`, além do `PlaylistAdder`, do `m3u` e do `queue.json`;
  - `CLAUDE.md` da raiz, seção Arquitetura: uma frase que remete ao `src/CLAUDE.md`. O arquivo precisa ficar abaixo de 40 mil caracteres;
  - `TODO.md`: um item "Histórico, Online e playlists de verdade (2026-11-15)", com o que só o celular confere (os seletores do Android no exportar e importar, o título do Image Board Helper e a reprodução de verdade);
  - `tests/CLAUDE.md`: como escrever um teste de tela com a `UiHarness`.
  - `docs/superpowers/specs/…-design.md`: só se algo mudou durante a implementação.

- [ ] **Passo 1: escreva a documentação.** **Passo 2: commit**, com a mensagem `docs: History, Online and real playlists`.
- [ ] **Passo 3: integre a branch.**
  - `git fetch origin && git rebase origin/main`;
  - os testes, o lint e o build na nuvem, de novo;
  - e a skill superpowers:finishing-a-development-branch.
  - **Nunca force push na `main`.**
