# Histórico, Online e playlists de verdade — design

2026-11-15. Conversa com o usuário nesta data; aprovação pendente.

## A intenção

Hoje tudo o que se toca entra na playlist que está na gaveta (`PlayerSession::open()` → `PlaylistModel::insertAfterCurrent()`): um arquivo tocado no navegador, um item da Home, um "Abrir com", um link. A "Playlist 1" virou um histórico, e uma playlist de verdade (uma lista que se monta de propósito) não existe. O usuário quer separar as três coisas:

- **Histórico:** o que foi tocado, sozinho, como já acontece hoje, mas numa aba própria.
- **🌐 Online:** os links assistidos sem baixar (o ▶ Media Player do Image Board Helper, um link colado, um YouTube compartilhado), guardados para não se perderem.
- **Playlists:** só recebem o que o usuário adiciona, por um **+** que pergunta em qual playlist quando há mais de uma. Elas podem ser fechadas sem se perderem, reabertas depois, e exportadas ou importadas como `.m3u8`.

E pediu, sobre o código: **cada lista é um sistema próprio, e o "adicionar à playlist" também**, sem um código soldado no outro.

## Objetivos

1. Uma aba **Histórico** fixa na gaveta, automática: o mais recente em cima, sem repetir. Um link aparece nela com um 🌐.
2. Uma aba **🌐 Online** fixa na gaveta, automática, só com links. Ela não se esvazia sozinha e não tem limite.
3. As playlists só mudam por ação do usuário. Tocar algo não as altera mais.
4. Um **+** em cada item do Histórico e do Online, no navegador de arquivos (arquivos e pastas) e no "Add this folder" da Home. O menu do item ganha "Adicionar a uma playlist…". Com mais de uma playlist, o **+** abre uma janela de escolha.
5. O ✕ de uma aba **fecha** a playlist em vez de apagá-la. As fechadas ficam numa lista de salvas, de onde se reabrem ou se apagam de vez.
6. **Exportar** uma playlist para um `.m3u8` e **importar** um `.m3u8` como playlist nova.
7. Na atualização, o que está nas abas de hoje preenche o Histórico (os arquivos) e o Online (os links). As abas continuam como playlists, para o usuário apagar o que não quiser.

## O que não entra

- O link da página do post no Image Board Helper: ele manda só o link do arquivo de vídeo. Isso exigiria um extra novo nos dois repositórios, e fica para depois.
- Sincronizar playlists entre aparelhos e editar um `.m3u8` no lugar. O import faz uma cópia.
- Um "Abrir com" para arquivos `.m3u8` vindos de outros apps (o filtro no manifesto). Fica para depois; o import é pelo seletor de arquivos.

## O que tornaria isto um fracasso, mesmo funcionando

- Perder o que existe hoje: as playlists, as posições salvas ("Continue watching") ou um link do Online.
- O Histórico ou o Online saberem um do outro, ou o `PlayerSession` ganhar cadeias de `if (histórico) … else if (online)`. Isso é o código soldado que o usuário recusou.
- Uma tela que trava: as gravações em disco continuam fora da thread da GUI (`StateFile`), como manda o `CLAUDE.md` da raiz.
- O `+` perguntar quando não há escolha a fazer.

## Restrições do projeto

- QML só para UI e I/O. Toda decisão fica em C++: o que gravar, a ordem, o limite, o que toca em seguida, qual playlist recebe.
- QML fortemente tipado: o que o C++ entrega é um value type `Q_GADGET` ou um `QList` dele, todo `Q_PROPERTY` é `FINAL`, e a categoria compiler do `qmllint` fica limpa.
- Toda lista salva passa pelo `StateFile` (reflect-cpp, `rfl::DefaultIfMissing`, `QSaveFile` numa thread própria).
- Estilo Google, `clangd --check` limpo, nenhum `reinterpret_cast`, e `#include "moc_<name>.cpp"` em todo `.cpp` com `Q_OBJECT`.
- O teste vem primeiro: um `tests/tst_<name>.cpp` por peça, rodado na nuvem (workflow `Tests`).
- O app precisa funcionar sem "Acesso a todos os arquivos".

## Abordagens

- **A. O Histórico e o Online como tipos de `PlaylistModel` dentro do `PlaylistLibrary`** (um campo `kind` no `playlists.json`). Era o caminho com menos código e reaproveitava a gaveta inteira. Custo: o `PlaylistModel` ganharia vários `if (kind == …)`, e as três listas ficariam presas no mesmo arquivo e na mesma classe.
- **B. Sistemas separados, cada um com classe e arquivo próprios** (`history.json`, `online.json`, `playlists.json`), que só compartilham um contrato. Custo: mais código, e a gaveta passa a falar com o contrato em vez de falar com o `PlaylistModel`.
- **C. O Histórico só no `PositionBook`** (descartada): ele só anota vídeos parados no meio, então perderia os vistos até o fim e as imagens.

**Escolhida: B**, pelo usuário, com o pedido explícito de que nenhum sistema dependa de outro. O contrato abaixo é o que torna isso possível sem duplicar a gaveta: cada lista implementa a mesma "tomada", e a interface, o player e as posições só conhecem a tomada.

## As decisões do usuário

- Aba Histórico, aba Online e a escolha de playlist no **+**.
- Salvar e carregar das duas formas: fechar e reabrir, e exportar e importar `.m3u8`.
- Um link aparece no Online e também no Histórico, onde leva um 🌐. A aba Online leva o emoji 🌐.
- Os itens do Histórico e do Online têm o próprio **+**.
- Na atualização, as abas de hoje viram o conteúdo do Histórico e do Online, e continuam como playlists.
- A abordagem B, sem código soldado.

## A arquitetura

### Peças neutras (antes de tudo, um commit só delas)

`PlaylistModel::nameOf()` e `isAt()` são usados em uns 15 arquivos. A montagem de uma entrada (nome, tipo, extensão, `movie`) e o aprendizado de formato e duração pelo `ThumbService` vivem dentro do `PlaylistModel`. Se o Histórico incluísse `playlistmodel.h` para reaproveitar isso, estaria soldado a ele. Por isso eles vão para um header neutro (por exemplo, `src/mediaentry.h`: `nameOf`, `isAt`, um `MediaEntry` com as funções que o descrevem e o atualizam a partir dos fatos do `ThumbService`), numa mudança mecânica e sem efeito visível. O `PlaylistModel` e o resto passam a incluir esse header.

### As duas interfaces

**`MediaList`** (`src/medialist.h`): a tomada de uma lista que a gaveta mostra. Uma classe abstrata, sem dados, derivada de `QAbstractListModel` (assim a QML pode tipar `required property MediaList list`):
- **Papéis comuns:** `source`, `name`, `kind`, `thumbnail`, `duration`, `aspect`, `ext` e `isLink`, com os mesmos nomes em todas as listas. O `TileLayout` já recebe um `QAbstractItemModel`.
- **Leitura:** `count`, `title`, `source(i)`, `name(i)`, `indexOf(source)` e `sources()`.
- **Manutenção:** `relocate(from, to)` e `removeAt(url)`, para renomear e apagar arquivos.
- **Capacidades:** propriedades `FINAL` (`reorderable`, `clearable`, `addable`) que dizem à gaveta quais botões mostrar. Assim a gaveta não pergunta "você é o Histórico?".
- O `PlaylistSearch` passa a filtrar qualquer `MediaList` (ele só lê `kNameRole`).

**`PlayQueue`** (`src/playqueue.h`): o que o `PlayerSession` toca.
- `currentIndex`/`setCurrentIndex`, `source(i)`, `count`, `nextIndex()`, `previousIndex()` e `resumeIndex()`.
- `shuffle` e `loop`.
- Os sinais `currentRemoved`, `currentIndexChanged` e `dataChanged`.

O `PlayerSession` troca o `PlaylistModel*` que segue por um `PlayQueue*`. Os métodos que usa hoje já são exatamente esses.

### Os sistemas

1. **`HistoryList`** (`history.json`): implementa `MediaList`.
   - `record(source, title)` põe o item no topo e, se ele já existia, o tira do lugar antigo. A comparação usa a chave do `PositionBook::keyOf`.
   - Guarda `seen_at` por entrada.
   - Limite de 500: o mais antigo sai.
   - `clear()`, `remove(i)` e `describe()` (o título e a duração de um link, quando chegam).
   - Ele não sabe de onde vêm os registros.
2. **`OnlineList`** (`online.json`): implementa `MediaList`.
   - O mesmo `record`, mas ignora tudo o que não for link.
   - Sem limite e sem `clear()`; só `remove(i)` pelo menu do item.
   - Não depende do `HistoryList`. O pouco código parecido (ordem, sem repetir) fica repetido nas duas classes, ou num helper neutro, mas nunca numa base comum com estado.
3. **Playlists** (`PlaylistLibrary` + `PlaylistModel`, `playlists.json`): o `PlaylistModel` implementa `MediaList` e `PlayQueue`.
   - Cada playlist ganha um **`id` estável** e uma flag **`open`**.
   - `close()` passa a pôr `open = false`; `remove()` apaga de vez; `reopen(id)` volta a abrir.
   - O modelo das abas mostra só as abertas; a Home mostra todas.
   - A biblioteca não exige mais "pelo menos uma": a gaveta pode mostrar o Histórico.
   - O `open()`, o `playSource()` e o `add()` do `PlayerSession` deixam de inserir nela.
4. **`PlaylistAdder`** (o "adicionar à playlist"): só conhece a `PlaylistLibrary`.
   - `targets()` devolve a lista tipada para a janela (`{id, name, count, open}`).
   - `needsChoice()`, `addTo(id, sources)` e `addFolderTo(id, folder)`. A listagem da pasta em segundo plano sai do `PlayerSession::addFolder()` e vem para cá.
   - `create(name)` devolve um id.
   - O sinal `added(playlistName, count)` alimenta o aviso e o ✓.
5. **`M3uFile`** (`src/m3ufile.h`): funções puras, sem Qt Quick.
   - `write(name, entries) → QByteArray` gera `#EXTM3U`, `#PLAYLIST:`, `#EXTINF:<s>,<título>` e o local: o caminho absoluto de um arquivo, a URL de um link, um `content://` como está.
   - `parse(bytes, base) → {name, entries}` resolve caminhos relativos contra a pasta do arquivo, aceita BOM e CRLF, e reconhece um **stream HLS** (`#EXT-X-TARGETDURATION`, `#EXT-X-STREAM-INF`…) para recusar o import com uma mensagem.
   - A biblioteca usa essas funções; elas não usam a biblioteca.
6. **`SnapshotQueue`** (a fila temporária): implementa `PlayQueue` sobre uma lista de fontes congelada.
   - É usada para tocar do Histórico, do Online, de uma pasta do navegador ou de um item da Home. Congelada porque o Histórico reordena a cada item tocado, e o "próximo" não pode pular.
   - A fila de uma pasta começa tocando o arquivo na hora e se completa quando a listagem chega (em segundo plano).
   - Nunca aparece como aba. É salva (`queue.json`, `StateFile`) para o "próximo" funcionar depois de reabrir o app.

### As ligações num lugar só

Um objeto de composição (por exemplo, `MediaLists`, `QML_ELEMENT`, instanciado no `Main.qml` como os outros) é o único que conhece todos:
- Ele liga o `PlayerSession::played(source, title)` (novo sinal, emitido quando uma entrada carrega) ao `record` do Histórico e do Online.
- Ele liga o `PlayerSession::described(…)` (o título e a duração de um link, vindos do `LinkResolver`) ao `describe` de cada um.
- Ele implementa o "dono de fontes" que hoje é a `PlaylistLibrary`: `allSources()` (a união de todas as listas, a fila salva incluída), `relocateAll()`, `removeAll()` e `nameFor()`.
- O `PlayerSession` (para o `PositionBook::forgetAllBut`, o `fileMoved` e o `fileRemoved`) e o `HomeFeed` (a busca e o `nameFor`) passam a falar com ele em vez de falar com a `PlaylistLibrary`.

**Consequência que precisa ser preservada:** um vídeo que só está no Histórico mantém a posição no "Continue watching", porque o Histórico entra no `allSources()`.

### O que toca em seguida (decisão minha)

A reprodução continua na lista em que se tocou:

| Onde se tocou | Fila | "Próximo" |
|---|---|---|
| Uma playlist (gaveta ou Home) | a própria `PlaylistModel` | o seguinte nela, como hoje |
| Um item do Histórico ou do Online | `SnapshotQueue` da aba, congelada no toque | o item de baixo |
| Um arquivo no navegador | `SnapshotQueue` da pasta, na ordem que o navegador mostra | o próximo arquivo da pasta |
| A Home (For you, Continue watching, uma pasta, a busca) | `SnapshotQueue` da pasta do item, por nome natural | o próximo arquivo da pasta |
| Um link (Image Board Helper, colado, compartilhado) ou um "Abrir com" | `SnapshotQueue` do Online, a partir dele | o link de baixo no Online |
| Um `content://` solto | só ele | nada |

O shuffle e a repetição valem para a fila que toca. O "Tocar a seguir" do menu do item entra na fila que toca.

**Como o player recebe a fila:**
- `PlayerSession::playFrom(MediaList* list, int row)`. Se a lista também é uma `PlayQueue` (`qobject_cast`, uma playlist), ela toca ao vivo. Senão, uma `SnapshotQueue` é montada com o `list->sources()` do momento. O player só conhece as duas interfaces, nunca as classes concretas.
- `playAmong(source, sources)`: o navegador passa a própria ordem (`QList<QUrl>`, a de quem mostra), e a Home passa o `mediaInFolder()` da pasta do item (`src/foldermedia.h`, que já existe), calculado em segundo plano.
- `playLink(url)`: a fila é o link seguido do resto do Online, sem ele. O link ainda não foi gravado quando a fila é montada, porque o registro só acontece no `played`.
- A busca da gaveta já entrega a linha na lista de origem (hoje `playlistRow`), que vira um nome genérico (`listRow`).

## A interface

### A gaveta

```
 🕘 Histórico   🌐 Online   ▶ Filmes 12 ✕   Anime 48 ✕   ＋   📂
```

- O Histórico e o Online vêm primeiro e não têm ✕.
- O **＋** cria uma playlist. O **📂** abre as salvas, ou seja, as fechadas, com reabrir, exportar e apagar de vez.
- O cabeçalho mostra só o que a lista permite (as capacidades da `MediaList`):

| Lista | Busca | Vistas | Ordenar | Repetir | Lixeira | Adicionar arquivo/pasta | Arrastar ≡ |
|---|---|---|---|---|---|---|---|
| Histórico | sim | sim | não | não | limpa o Histórico | não | não |
| 🌐 Online | sim | sim | não | não | não | não | não |
| Playlist | sim | sim | sim | sim | esvazia | sim | sim |

- No Histórico, um link mostra 🌐 no canto do quadro (o papel `isLink`).
- No Histórico e no Online, cada quadro tem um **+** que abre a escolha de playlist.
- O menu de uma playlist (segurar a aba, ou o menu dela na Home) tem: Renomear, Exportar `.m3u8`, Fechar e Apagar.
- O menu do item (`FileActions::actionsFor`) recebe uma `MediaList` em vez de um `PlaylistModel`, e as ações de linha seguem as capacidades dela:
  - "Mover para o topo/fim" só aparece numa lista `reorderable`.
  - "Remover" vira "Remover do Histórico", "Remover do Online" ou "Remover da playlist".

### A janela "Adicionar a…"

```
┌─ Adicionar a… ──────────────┐
│  ▶ Filmes            12     │
│    Anime             48     │
│    Músicas (salva)   30     │
│  ＋ Nova playlist…          │
└─────────────────────────────┘
```

- **Nenhuma playlist:** a janela pede só o nome de uma nova ("Playlist 1" já escrito).
- **Uma playlist:** sem janela, adiciona direto e mostra o aviso "Adicionado a “X”".
- **Mais de uma:** a janela, com as abertas primeiro e as salvas depois (decisão minha: também se adiciona a uma salva sem abri-la).
- Ela aparece no **+** do navegador (arquivo e pasta), no **+** dos itens do Histórico e do Online, no "Adicionar a uma playlist…" do menu do item (que substitui o "Add to the end of the playlist") e no "Add this folder" da Home.
- **Exceção (decisão minha):** os botões "Add file" e "Add folder" do cabeçalho de uma playlist abrem o navegador já mirando nela, com um aviso "adicionando a “X”". Nesse caso o **+** vai direto para ela, sem perguntar, porque o usuário já escolheu.

### A Home

- A seção Playlists lista as abertas e as salvas. Tocar numa salva a reabre e a toca.
- Ganha um "Importar .m3u8".

### Exportar e importar

- **Exportar** usa o seletor "Salvar como" do Android (`ACTION_CREATE_DOCUMENT`), com o nome da playlist e `.m3u8`. Funciona sem "Acesso a todos os arquivos". O navegador do app não lista `.m3u8` (`FileBrowser` mostra só mídia), por isso não serve aqui.
- **Importar** usa o seletor de arquivos do Android (`ACTION_OPEN_DOCUMENT`, tipos `audio/x-mpegurl`, `application/vnd.apple.mpegurl`, `audio/mpegurl`, e `*/*` como reserva).
  - O resultado é uma playlist nova e aberta, com o nome do `#PLAYLIST:` ou do arquivo.
  - Um arquivo que não existe mais entra mesmo assim (ele pode estar num cartão que não está montado).
  - Um stream HLS é recusado com a mensagem "Isto é um stream de vídeo, não uma playlist".
- A leitura e a escrita de um `content://` ficam fora da thread da GUI.

## Os dados

```cpp
// history.json / online.json: um arquivo cada, um tipo cada
struct SavedSeen {
  std::string source;
  int64_t seen_at = 0;               // s desde 1970
  std::optional<std::string> title;  // de um link
  int64_t duration = -1;
  std::optional<double> aspect;
};
struct SavedHistory { int version = 1; std::vector<SavedSeen> entries; };  // o mais novo primeiro
struct SavedOnline  { int version = 1; std::vector<SavedSeen> entries; };

// playlists.json: SavedPlaylist ganha
//   std::string id;    // estável; vazio num arquivo antigo → gerado na leitura
//   bool open = true;  // false: fechada (salva)
// SavedLibrary: shown/playing passam a ser ids (std::string), lidos dos ints antigos.
```

Se o `history.json` e o `online.json` usam a mesma struct ou duas iguais, quem constrói decide. O que não pode acontecer é um tipo depender do outro.

## A migração (uma vez)

- **Quando:** só se o `history.json` **e** o `online.json` não existirem e o `playlists.json` (ou o `playlist.json` antigo) existir.
- **Histórico:** recebe os arquivos de todas as abas, sem repetir. A ordem é pela data do `PositionBook` (`at`, o mais recente primeiro) quando ela é conhecida. Depois vêm os outros, na ordem das abas e das entradas.
- **Online:** recebe os links, com a mesma regra.
- **As abas antigas ficam como estão, abertas** (decisão minha: nada some de vista, e o usuário fecha ou apaga o que quiser). Elas ganham `id` e `open = true`.
- Nada é apagado na migração, então não existe a janela de perda do `playlist.json` → `playlists.json`. Mesmo assim, os dois arquivos novos só contam como feitos depois de lidos de volta. Se o app cair no meio, a próxima abertura migra de novo.

## Os testes (primeiro, na nuvem)

- **`tst_historylist`:**
  - `record` põe no topo e não repete (a chave do `PositionBook`).
  - O limite de 500 tira o mais antigo.
  - `clear`, `relocate` e `removeAt` funcionam.
  - `snapshot`/`restore` voltam iguais.
  - Um link chega marcado `isLink`.
- **`tst_onlinelist`:**
  - Ignora arquivos.
  - Não tem limite.
  - `describe` troca o título.
  - Não é afetado por limpar o Histórico (dois objetos independentes).
- **`tst_m3ufile`:**
  - `write` → `parse` volta igual.
  - `#EXTINF` com título e duração.
  - Caminhos relativos, BOM, CRLF.
  - Um stream HLS é recusado.
  - Um link com `?query` passa intacto.
- **`tst_playlistlibrary` (ampliado):**
  - `close` mantém a playlist (`open = false`); `reopen` e `remove` funcionam.
  - Um arquivo antigo sem `id` e `open` lê como aberto e ganha `id`.
  - Os ints antigos de `shown`/`playing` viram ids.
- **`tst_snapshotqueue`:**
  - `next`/`previous`, shuffle e loop.
  - `currentRemoved`.
  - Completar a fila depois da listagem não muda o atual.
- **`tst_medialists`:**
  - **Um arquivo que só está no Histórico mantém a posição** depois do `forgetAllBut(allSources())` e de reabrir o app.
  - `relocateAll`/`removeAll` chegam às três listas e à fila.
- **`tst_migration`:**
  - Semeia uma vez só.
  - A ordem segue o `at`.
  - As abas ficam.
  - Rodar de novo não duplica nada.

Um stub do `ThumbService` já existe em `tests/stubs/`.

## A ordem de entrega

Cada fase compila, passa nos testes e pode ir para o celular sozinha.

1. **Peças neutras:** `mediaentry.h`, o `PlaylistSearch` sobre `MediaList`, e o `PlayerSession` sobre `PlayQueue`. Nada muda para o usuário.
2. **Histórico e Online:** `HistoryList`, `OnlineList`, `MediaLists`, o sinal `played`, a migração, as abas 🕘 e 🌐, o 🌐 no Histórico e o `open()` sem inserir em playlist.
3. **`SnapshotQueue`:** o "próximo" da tabela acima e a `queue.json`.
4. **`PlaylistAdder`** e a janela "Adicionar a…" em todos os lugares.
5. **Playlists salvas:** fechar sem apagar, o 📂, e reabrir e apagar na gaveta e na Home.
6. **`.m3u8`:** exportar e importar (Java: os dois seletores do Android).
7. **O título do Image Board Helper:** ler o `S.android.intent.extra.TITLE` que ele já manda (`PlayerActivity`/`OpenWith`), e usá-lo no Online e no Histórico.

## Decisões minhas (para o usuário conferir)

- O "próximo" segue a lista em que se tocou (a tabela acima).
- O Histórico tem limite de 500, e o Online não tem limite nem lixeira.
- O Histórico registra tudo o que carrega no player (vídeo, áudio, imagem, link) no momento em que carrega, não quando termina.
- As abas antigas ficam abertas depois da migração.
- A janela "Adicionar a…" também lista as playlists salvas. O "Add file/folder" do cabeçalho de uma playlist vai direto para ela.
- O app lê o título que o Image Board Helper já manda.
- A biblioteca pode ficar sem nenhuma playlist.
- Exportar e importar usam os seletores do Android.

## Deixado para quem constrói

- Os nomes exatos das classes e dos arquivos. Os sentidos acima são o que importa.
- Como registrar uma classe abstrata (`MediaList`, `PlayQueue`) no QML do Qt 6.12. Conferir na documentação (`QML_UNCREATABLE`/`QML_ANONYMOUS`/`QML_INTERFACE`) antes de confiar na memória.
- Se a fila salva (`queue.json`) guarda as fontes inteiras ou uma referência à lista de origem.
- O desenho exato do 🌐 no quadro e do 📂 nas abas, dentro do estilo da gaveta (Material escuro, nenhum preto puro).
- Se uma `SnapshotQueue` de pasta respeita os itens escondidos (`hide`) do navegador. A sugestão é que sim, porque ela usa o que o navegador mostra.
