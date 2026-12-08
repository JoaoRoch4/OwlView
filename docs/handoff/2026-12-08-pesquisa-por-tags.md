# Handoff: a pesquisa por tags, depois da Tarefa 11 (2026-12-08, 22:00 UTC)

Os créditos da conta acabaram. O próximo Claude, de outra conta, continua daqui.
O trabalho é o plano `docs/superpowers/plans/2026-12-08-pesquisa-por-tags.md`,
e o spec dele é `docs/superpowers/specs/2026-12-08-pesquisa-por-tags-design.md`.
Leia os dois antes de começar.

## Onde está

- **`main` em `5931124` (0.0.69).** As tarefas 1 a 11 do plano estão nela, e cada
  uma passou em Tests, no lint do QML (`build-apk.yml -f lint_only=true`), no X11
  e na revisão automática antes de entrar.
- Nenhum trabalho ficou fora da `main`. A branch da sessão anterior
  (`ccr-73fdb532-o5uigi`) foi apagada no merge do PR #28.
- **Faltam:**
  1. a Tarefa 12 (todo download do IBH no banco);
  2. a Tarefa 13 (a importação das tags de dentro dos arquivos);
  3. o Fechamento do plano.

| Tarefa | Commit | Versão | O que entrou |
|---|---|---|---|
| 1 | `f71b092` | 0.0.59 | o SQLite do vcpkg com FTS5 |
| 2 | `3250d9c` | 0.0.60 | o esquema 3 do `media.db` |
| 3 | `e27e49e` | 0.0.61 | título, tipo e tags de dentro dos arquivos no banco |
| 4 | `861aee5` | 0.0.62 | `SearchQuery`, a leitura da consulta |
| 5 | `7d58408` | 0.0.63 | `candidates`, sugestões e `tagsOf` |
| 6 | `ede8ff9` | 0.0.64 | a pontuação e a ordem |
| 7 | `b93070d` | 0.0.65 | a pesquisa da Home no banco (`SearchService`) |
| 8 | `0d49aa7` | 0.0.66 | as sugestões de tag enquanto digita |
| 9 | `b8536c4` | 0.0.67 | a lista da gaveta e o navegador pesquisam no banco |
| 10 | `dbd1f3d` | 0.0.68 | a lista de sugestões e os filtros (tipo, mínimo de termos) na tela |
| 11 | `5931124` | 0.0.69 | as pesquisas recentes e favoritas na Home (☆ e ⌄) |

### A Tarefa 11, em detalhe (a última)

- **`src/library/search/savedsearches.{h,cpp}`**
  - Guarda as listas em `searches.json` pelo `StateFile`.
  - `SavedSearch` é um value type: `text`, `kind`, `minTerms`.
  - As listas são `recent` (até 15) e `favorites`, mais `listed` (as favoritas e depois as recentes, que é a ordem do menu).
  - `current` é a pesquisa da barra, ligada pelo QML. `currentKeepable` e `currentFavorite` são do C++, para o QML só mostrar.
  - `currentChanged` é um sinal à parte para o menu não ser refeito a cada letra digitada.
- **`MediaPlayer/HomeScreen.qml`**
  - O ☆ (`searchFavorite`) fica ao lado do campo.
  - O ⌄ (`savedSearches`) é um chip só com o ícone do histórico, no fim da linha dos filtros. Ele abre um `SmoothMenu` com um `Instantiator` (`import QtQml.Models`, `onObjectAdded: insertItem`).
  - A busca é guardada no Enter, ao escolher uma mídia do resultado e ao fechar a busca.
  - O ☆ e o ⌄ ficam separados porque, em 360 dp, os dois juntos na linha dos filtros passavam da largura da tela.
- **Testes:** `tests/tst_savedsearches.cpp` (8 casos) e mais dois em `tests/tst_ui_homesearch.cpp` (`aStarredSearchComesBack`, `enterKeepsItWithItsFilters`).

## O que fazer, na ordem

### 1. Tarefa 12: todo download do IBH no banco

Comece pelo texto da tarefa no plano.

**A pergunta:** as três rotas terminam com o post e as tags no `media.db`, achável por `MediaDb::candidates()`? As rotas são:
- o intent `MODE=download`, com `POST_URL`, `POST_SITE` e `POST_ID`;
- o `reduce`;
- o `ScriptBridge`.

**O que já existe:**
- O `importPost` (`src/library/post/postimport.cpp`, ~linha 103) chama `db->putPost(KeptPost{path, sha256, info})`.
- O `DownloadManager` chama o `importPost` em `src/jobs/downloadmanager.cpp:863`, `:886` e `:994`.

**A conferir:**
- Os testes primeiro, um por rota, com os stubs de curl e yt-dlp que o `tst_downloadmanager` já usa.
- Se o título e o tipo da Tarefa 3 chegam ao `putPost`.
- Se o caminho do `ScriptBridge` passa pelo mesmo `importPost`.

Corrija só o que os testes mostrarem que falta.

### 2. Tarefa 13: a importação das tags de dentro dos arquivos

Está no plano:
- `MediaIndex` lê, em lotes de 50, os arquivos cujo `modified` difere do `tagsReadAt()`;
- para entre os lotes quando o app sai da tela (um `std::atomic<bool>` que a thread da GUI atualiza);
- usa `stl::fileinfo::readTags` do owl-stl;
- `main()` chama `stl::fileinfo::setUpXmp()` antes de qualquer thread.

Item 5 do "Review Focus": `importResumesWhereItStopped`.

### 3. O Fechamento

- `docs/file-index.md`, `docs/api/namespaces.dox`, `TODO.md` e `done.md`.
- O **Build APK completo** na branch (não só o lint): é o que prova que o Android compila o FTS5. Mais o X11 verde.

## Como se trabalhou (o que o usuário pediu nesta sessão)

### Push e `main`

- **Branch e PR:** cada tarefa vai num commit numa branch de trabalho, com o push e um PR em rascunho.
- **Teste na nuvem:** dispare os testes e o lint:
  ```sh
  gh workflow run tests.yml --ref <branch> -R JoaoRoch4/OwlView
  gh workflow run build-apk.yml --ref <branch> -R JoaoRoch4/OwlView -f lint_only=true
  ```
  O X11 e a revisão rodam sozinhos no PR.
- **Merge:** com tudo verde, avance a `main` até o commit verde: `git push origin <sha>:main`, só se a `main` for ancestral dele. Em 2026-12-08 o usuário respondeu "Sempre": não precisa perguntar. Vermelho ou não rodado nunca vai.

### Testes

- **Testes só na nuvem**, nunca no celular: são lentos e esquentam.
- O usuário pede uma tarefa por vez ("continua com a tarefa N"). No fim de cada uma, conte o que mudou para ele, em português.

### Regras de código do projeto

Valem as do `CLAUDE.md`, mais estas que pesaram aqui:
- **QML só UI, e tipado:** `Q_GADGET` + `QML_VALUE_TYPE` + `QML_STRUCTURED_VALUE`, propriedades `FINAL`, funções anotadas, `objectName` para os testes.
- **Ícones:** Lucide em `MediaPlayer/icons/`, listados no `MediaPlayer/CMakeLists.txt`.
- **Toda lista salva passa pelo `StateFile`:**
  - leitura com `rfl::json::read<T, rfl::DefaultIfMissing>`, e `setAside()` numa falha;
  - escrita com `setSnapshot(...)` e `markDirty()`.
- **Header com `Q_OBJECT`:** o `.cpp` termina com o include do moc.
- **Código novo:**
  - formate com `clang-format-23 -i`;
  - o patch do `VERSION` sobe no mesmo commit;
  - o arquivo novo entra no `docs/file-index.md`, em ordem alfabética.
- **Arquivos novos em `src/` e `tests/`:**
  - um fonte novo entra no `CMakeLists.txt` da raiz;
  - um teste entra em `tests/CMakeLists.txt` (`add_qt_test(...)`), e os fontes do app de que ele precisa vão na lista `AppTypes`.
- **Tradução**, com o Qt de `/opt/Qt/6.12.1/gcc_64/bin`:
  ```sh
  lupdate -source-language en -target-language pt_BR -locations relative -no-obsolete \
    -extensions qml,cpp,h MediaPlayer MediaControls Config src -ts i18n/qtmediaplayer_pt_BR.ts
  ```
  Depois de traduzir, `lrelease` precisa mostrar "0 unfinished".

## O ambiente na nuvem

Se o próximo Claude estiver numa sessão na web: o script de setup do ambiente era da conta anterior e não vai junto.

- **Script de setup:** está no repositório, em `.github/claude-web-setup.sh` (fica: não apague com o handoff). Ele instala:
  - os pacotes do Ubuntu da lista `.github/apt/claude-web.txt`:
    - o clang 23 do `apt.llvm.org` (com o clang-format e o clang-tidy) e o JDK 25;
    - o X11 (Xvfb, xdotool, imagemagick, ffmpeg) e o OpenGL por software do Mesa (llvmpipe, OpenGL 4.5, conferido com o `glxinfo`);
    - as bibliotecas do Qt de desktop que o tests.yml e o x11.yml instalam;
    - os headers do SQLite;
  - o SDK e o NDK r30, o Qt 6.12.1 de Android com o de desktop, e o vcpkg no commit do celular.
  - Ele também escreve o `/opt/owlview/env.sh`.
- **Proposta ao usuário:** num ambiente próprio, passe o script ao `create_environment`. O usuário aprova pela tela.
- **O proxy da nuvem recusa os tarballs do GitHub:** o `vcpkg-fetch.sh` que o script escreve os refaz pelo `git archive`.

**Testes rápidos na sessão:** `tests/quick/` (fica no repositório: não apague com o handoff) é um projeto CMake à parte, com o Qt de desktop e o SQLite do sistema. O comando está no topo do `tests/quick/CMakeLists.txt`, e ele roda com o `ctest`.
- **O que ele faz:**
  - compila e roda os testes puros da pesquisa (`QUICK_TESTS`: `searchquery`, `searchscore`, `tagscope` e `tagsuggestions`);
  - compila e roda o `tst_savedsearches`, com a reflect-cpp clonada (`-DRFL_DIR=…`);
  - só compila os testes de tela da pesquisa (o alvo `chk`), que precisam do app inteiro para rodar.
- Em 2026-12-08 os 5 passaram aqui, em 4 s.
- **Para um teste novo:** ponha o nome em `QUICK_TESTS`. Se ele precisar de outros fontes do app, junte-os à lista `core`.
- **Limite:** ele não substitui os Tests da nuvem, que rodam tudo. É só para achar erro mais cedo.

## Prompt para o próximo Claude

> Continue a pesquisa por tags do OwlView. Leia
> `docs/handoff/2026-12-08-pesquisa-por-tags.md`, o plano
> `docs/superpowers/plans/2026-12-08-pesquisa-por-tags.md` e o spec dele.
> As tarefas 1 a 11 estão na `main` (0.0.69). Faça a Tarefa 12, testes
> primeiro, e rode os testes na nuvem. Com tudo verde, ponha na `main` e me
> conte o que mudou. Depois espere eu pedir a Tarefa 13.

Quando a Tarefa 12 entrar, apague este handoff e a pasta dele no mesmo commit.
