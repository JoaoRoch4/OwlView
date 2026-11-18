# Downloads em paralelo, pausa, pastas por tipo e imagens pela libcurl — plano

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Objetivo:** a aba Downloads baixa até 4 links ao mesmo tempo, pausa e continua de onde parou, salva vídeos/GIFs e imagens em pastas escolhidas pelo seletor do Android, e baixa imagens pela libcurl em vez do yt-dlp.

**Arquitetura:** o `DownloadManager` continua dono da lista, da fila e do `downloads.json`; a thread única vira 4 threads na mesma fila, cada download ganha uma pasta de trabalho estável (onde fica o `.part`) e um motor (yt-dlp ou libcurl, este num arquivo novo, `filefetch`). As pastas ficam no grupo `downloads` do QSettings, como a qualidade; o seletor do Android (`TreePicker`) devolve a escolha por um método nativo.

**Tecnologias:** C++23, Qt 6.12 (Qt Quick, Qt Test), libcurl (vcpkg, mbedTLS), yt-dlp (youtubedl-android no Android, o do PATH fora dele), JNI.

**Spec:** `docs/superpowers/specs/2026-11-18-downloads-paralelos-design.md`

**Onde:** worktree `~/projects/QtMediaPlayer/.claude/worktrees/downloads-parallel`, branch `downloads-parallel` (a partir do `main` `0de33be`). Os comandos abaixo partem dela.

## Restrições globais

- No máximo **4** downloads correndo: `DownloadManager::kMaxRunning = 4`, um lugar só.
- `enum Status { Queued, Running, Done, Failed, Cancelled, Paused }`: `Paused` no fim, os números salvos não mudam.
- Pastas padrão: `FileBrowser::storagePath() + "/Movies"` ("Vídeos e GIFs") e `+ "/Pictures"` ("Imagens"), criadas se faltarem. Uma pasta escolhida que falta ou não aceita escrita faz o download falhar.
- Destino: `.gif` e tudo do yt-dlp → "Vídeos e GIFs"; outra imagem → "Imagens". Motor: link direto (`linkFileName()`) com `mediaKindOf() == MediaKind::kImage` → libcurl; o resto → yt-dlp.
- Pasta de trabalho: `<raiz>/downloads/<work>`, `<work>` uma chave estável por download salva no `downloads.json`. A raiz, no Android, é o `getNoBackupFilesDir()` do app (pelo JNI): fora do cache, que o Android esvazia, e fora do backup automático, que o manifesto não desliga (um `.part` grande estouraria a cota de 25 MB e o backup das playlists falharia junto). Fora do Android, `AppLocalDataLocation`.
- Nada de disco, cópia de arquivo nem `fsync` na thread da GUI: apagar a pasta de trabalho de um cancelado ou tirado da lista e criar a pasta padrão também vão para uma thread de trabalho.
- C++ no estilo Google (o hook formata; `clang-format --dry-run --Werror` limpo), `clangd --check=<file> --check-locations=false` sem diagnóstico, todo `Q_PROPERTY` `FINAL`, todo `src/<name>.cpp` com `Q_OBJECT` termina com `#include "moc_<name>.cpp"  // IWYU pragma: keep`. Casts de API C com `std::bit_cast`, nunca `reinterpret_cast`.
- QML tipado (categoria compiler do qmllint limpa), funções anotadas, nada de `var`. Textos da UI em inglês com `qsTr`, como o resto do app.
- Arquivo editado que está num bloco unity sai do bloco antes (`cmake/unity.cmake`; só o `imagefetch.cpp` está, em `BLOCK:media`). Arquivos novos ficam fora dos blocos.
- Nenhum raw string literal (`R"(…)"`) num `tst_*.cpp` (o moc do Termux falha).
- Commits: `git -c user.name='João Rocha' -c user.email='131301406+JoaoRoch4@users.noreply.github.com' commit …`, mensagem em inglês no estilo do repositório, com `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`. Push só com o OK do usuário.

## Foco da revisão

1. **Pausar no instante em que o motor termina com sucesso:** o arquivo já está na pasta, então o download fica `Done`, não `Paused`. Teste na Tarefa 3 (`pauseRacingTheEndStaysConsistent`).
2. **Fechar o app com 4 correndo:** ao abrir, os 4 voltam para a fila e continuam nas mesmas pastas de trabalho. Teste na Tarefa 3 (`runsCutByQuittingGoOnInTheirWork`).
3. **O mesmo link de imagem duas vezes ao mesmo tempo:** os dois terminam `Done` no mesmo arquivo, sem `nome (1).jpg` nem erro. Teste na Tarefa 4 (`theSameImageTwiceEndsInOneFile`).
4. **Trocar a pasta com um download pausado:** ao continuar, ele vai para a pasta nova (a pasta é lida quando o download começa). Teste na Tarefa 3 (`aResumedOneGoesToTheFolderOfNow`).
5. **Servidor sem `Content-Length`:** o progresso mostra o que chegou sem porcentagem e o download termina. Teste na Tarefa 4 (`aFileOfUnknownSizeCompletes`).

---

### Tarefa 1: as pastas por tipo e o yt-dlp falso dos testes

**Arquivos:**
- Criar: `tests/fakeytdlp.h`
- Modificar: `src/downloadmanager.h`, `src/downloadmanager.cpp` (o `folder_`/`downloadFolder()` e as propriedades `folder`/`folderName` saem), `MediaPlayer/DownloadsView.qml` (as duas linhas "Saved in %1, one at a time." passam a usar `videoFolderName`; o texto final é da Tarefa 6)
- Testar: `tests/tst_downloadmanager.cpp`

**Interfaces:**
- Produz, em `DownloadManager`:
  - `enum FolderKind { Videos, Pictures }; Q_ENUM(FolderKind)`
  - `Q_PROPERTY(QString videoFolder …)`, `pictureFolder`, `videoFolderName`, `pictureFolderName` (todas `READ … NOTIFY foldersChanged FINAL`; o nome é o `QFileInfo::fileName()` do caminho)
  - `QString folderOf(FolderKind kind) const;` (o caminho efetivo: o salvo, ou o padrão)
  - `void setFolder(FolderKind kind, const QString& path);` (grava em `downloads/videoFolder` ou `downloads/pictureFolder`; vazio volta ao padrão; emite `foldersChanged`)
  - sinal `void foldersChanged();`
  - As duas pastas também copiadas sob o `mutex_`, para as threads de trabalho lerem quando um download começa.
- Produz, em `tests/fakeytdlp.h`, `class FakeYtDlp` (só cabeçalho): o construtor escreve um script `yt-dlp` num `QTemporaryDir`, dá `chmod 755`, põe a pasta na frente do `PATH` (`qputenv`) e cria o arquivo de espera; `void release();` apaga o arquivo de espera (as execuções terminam); o destrutor solta a espera e devolve o `PATH`; `QStringList starts() const;` (uma linha por execução: `"<pid> <temp> <home>"`); `bool overlapped() const;`; `QString log() const;`. O script (POSIX `sh`) é o contrato dos testes:

```sh
#!/bin/sh
# yt-dlp for the tests: logs where it would write, waits while the hold
# file exists, then saves a small file as yt-dlp would.
home=; temp=; print=
while [ $# -gt 0 ]; do
  case "$1" in
    -P) case "$2" in home:*) home=${2#home:} ;; temp:*) temp=${2#temp:} ;; esac; shift ;;
    --print-to-file) print=$3; shift 2 ;;
  esac
  shift
done
mkdir -p "$temp"
if [ -f "$temp/.pid" ] && kill -0 "$(cat "$temp/.pid")" 2>/dev/null; then
  echo overlap >> "$FAKE_YTDLP_LOG"
fi
echo $$ > "$temp/.pid"
echo "start $$ $temp $home" >> "$FAKE_YTDLP_LOG"
echo "[download] Destination: $temp/fake.mp4"
while [ -e "$FAKE_YTDLP_HOLD" ]; do
  echo "[download]  50.0% of 1.00MiB at 1.00MiB/s ETA 00:01"
  sleep 0.1
done
mkdir -p "$home"
echo data > "$home/fake-$$.mp4"
echo "$home/fake-$$.mp4" > "$print"
```

- [ ] **Passo 1: os testes que falham.** Em `tst_downloadmanager.cpp`, o `init()` passa também a fazer `QSettings().remove("downloads")`. Testes novos:
  - `theFoldersDefaultToMoviesAndPictures`: `folderOf(Videos) == FileBrowser::storagePath() + "/Movies"`, `folderOf(Pictures) == … + "/Pictures"`, `videoFolderName == "Movies"`.
  - `aPageIsSavedInTheVideoFolder`: com `FakeYtDlp` solto (`release()` antes) e `setFolder(Videos, <tmp>/V)`, `download("https://x.test/v")` → `QTRY_COMPARE` status `Done`; `starts()` tem uma linha cujo `<home>` é `<tmp>/V`; o arquivo `kFileRole` está dentro de `<tmp>/V`.
  - `aFolderSetIsKept`: `setFolder(Pictures, p)`; um `DownloadManager` novo tem `folderOf(Pictures) == p`; `setFolder(Pictures, {})` volta ao padrão. `QSignalSpy` em `foldersChanged` conta 2.
  - `aMissingFolderFails`: `setFolder(Videos, <tmp>/gone)` (não existe) → o download termina `Failed`, `starts()` vazio, e o `kDetailRole` cita a pasta.
- [ ] **Passo 2:** `cd tests && cmake --preset termux && cmake --build --preset termux && ctest --preset termux -R downloadmanager` (nativo: `native sh -c '…'` a partir da worktree; ou só na nuvem, ver Tarefa 8). Esperado: os quatro falham (não compilam: `folderOf`, `FolderKind`, `setFolder`).
- [ ] **Passo 3:** implementar. O `-P home:` do yt-dlp passa a ser a pasta "Vídeos e GIFs" lida quando o job sai da fila; a padrão é criada com `QDir().mkpath` na thread de trabalho, quando o job começa (nunca num getter), a escolhida não (falta = `Failed`, com `tr("Can't write to %1.")`). Trocar as duas linhas do `DownloadsView.qml` para `root.downloads.videoFolderName`.
- [ ] **Passo 4:** os testes da Tarefa 1 e os antigos do `tst_downloadmanager` e do `tst_ui_downloads` passam.
- [ ] **Passo 5:** commit `DownloadManager: videos and pictures each in a folder of their own, Movies and Pictures by default` com `tests/fakeytdlp.h`.

### Tarefa 2: até 4 downloads ao mesmo tempo

**Arquivos:**
- Modificar: `src/downloadmanager.h`, `src/downloadmanager.cpp`
- Testar: `tests/tst_downloadmanager.cpp`

**Interfaces:**
- Consome: `FakeYtDlp`, `setFolder` (Tarefa 1).
- Produz: `static constexpr int kMaxRunning = 4;` e `Q_PROPERTY(int maxRunning READ maxRunning CONSTANT FINAL)` (para o texto da UI); `QList<QThread*> threads_` no lugar de `thread_`; `QSet<int> running_` no lugar de `int running_`.

- [ ] **Passo 1: os testes que falham.**
  - `fourRunAtOnce`: `FakeYtDlp` segurando, 5 `download()` → `QTRY_VERIFY` 4 com status `Running` e 1 `Queued` (o mais antigo dos 5, que é a última linha, é um dos que correm; a fila sai na ordem de chegada); `release()` → `QTRY_VERIFY` os 5 `Done`; `overlapped() == false`.
  - `quittingStopsEveryRun`: 4 correndo; destruir o `DownloadManager` leva menos de 5 s (`QElapsedTimer`) e não deixa nenhum pid dos `starts()` vivo (`::kill(pid, 0) != 0`, de `<signal.h>`; o Termux não garante um binário `kill`).
- [ ] **Passo 2:** rodar; `fourRunAtOnce` falha (só 1 `Running`).
- [ ] **Passo 3:** implementar: `kMaxRunning` threads (`QThread::create` com o `lowerThisThread()` de hoje) no mesmo `run()`; o `cancel()`, o `post()` e o destrutor passam a olhar o conjunto (o destrutor cancela todos e faz `wake_.wakeAll()`). `updateService()`: título como hoje; com mais de um correndo, o texto vira `tr("%1 running · %2 waiting")` e a porcentagem `-1`; com um só, o de hoje.
- [ ] **Passo 4:** os testes passam, os antigos também.
- [ ] **Passo 5:** commit `DownloadManager: up to 4 downloads at once`.

### Tarefa 3: pausar e continuar

**Arquivos:**
- Modificar: `src/downloadmanager.h`, `src/downloadmanager.cpp`
- Testar: `tests/tst_downloadmanager.cpp`

**Interfaces:**
- Consome: `FakeYtDlp`, `kMaxRunning`, `setFolder`.
- Produz, em `DownloadManager`:
  - `Paused` no fim do `enum Status`.
  - `Q_PROPERTY(int paused READ paused NOTIFY countsChanged FINAL)` (quantos pausados).
  - `Q_INVOKABLE void pause(int row);` (um `Queued` ou `Running`), `Q_INVOKABLE void resume(int row);` (um `Paused`), `Q_INVOKABLE void pauseAll();`, `Q_INVOKABLE void resumeAll();`.
  - Em `Entry`, `SavedDownload` e `Job`: `work` (a chave; `QUuid::createUuid().toString(QUuid::Id128)` ao entrar na lista, ou no `load()` para uma entrada antiga sem ela). `SavedDownload::work` é `std::string`, lido com o `rfl::DefaultIfMissing` de hoje.
  - `QString workPath(int row) const;` (para os testes: a pasta de trabalho de uma linha).
  - `SavedDownload` montado com inicializadores designados (`{.page = …, .work = …}`), no `load()` e no snapshot: a `script-bridge` acrescenta `referer` e `named` à mesma struct, e um merge que trocasse campos posicionais compilaria com os dados nos campos errados.
  - Um `QSet<int> paused_` sob o `mutex_`, ao lado do `cancelled_`: a thread de trabalho sabe se a parada foi pausa (guarda a pasta) ou cancelamento (apaga).
- Regras (o spec, "`Paused` em cada regra"): ativo = `Queued`/`Running` (`active()`, `updateService()`); terminado = `Done`/`Failed`/`Cancelled` (`hasFinished()`, `clearFinished()`); `cancel()` aceita também `Paused`; `cancel()` e `remove()` apagam a pasta de trabalho (a de um download que ainda corre só no `finish()`, depois que o motor parou de escrever nela); o `post()` ignora uma entrada `Paused` ou `Cancelled` (uma linha de progresso atrasada não a tira da pausa); o `finish()` de uma execução que salvou o arquivo vence a pausa (`Done`); o `load()` só põe na fila os `Queued` (um `Running` salvo já vira `Queued`, como hoje). Um job só sai da fila quando nenhuma execução anterior com a mesma chave ainda está terminando (um `QSet<QString> busy_works_` sob o `mutex_`; a thread pega o primeiro job livre e, se não há, espera). O `fetch()` do yt-dlp deixa de apagar a pasta de trabalho no começo; no fim apaga só num `Done`. **Continuar dá à entrada um id novo e mantém a chave**, como o `retry()` faz hoje: o yt-dlp de desktop nunca reaproveita um id de processo, e um `download-<id>` que ficou no `cancelled` dele (ou no `cancelled_`) mataria a execução retomada, e linhas atrasadas da execução velha cairiam na nova. O ↺ de um `Failed` mantém a chave (reaproveita o `.part`); o de um `Cancelled` ganha chave nova (o cancelamento descartou o parcial, e a pasta velha pode ainda estar sendo apagada). A pasta de um download que ainda corre é apagada pela própria thread de trabalho quando a execução termina, pela chave do `Job` (a linha pode já ter saído da lista); a de um parado, por uma tarefa no `QThreadPool::globalInstance()`.

- [ ] **Passo 1: os testes que falham.**
  - `pauseKeepsTheWorkAndResumeGoesOnInIt`: segurando, `download`, `QTRY` `Running`, `pause(0)` → status `Paused`, `QDir(workPath(0)).exists()`; `resume(0)` → `QTRY` `Running`; `starts()` tem 2 linhas com o mesmo `<temp>` (= `workPath(0)`); `overlapped() == false`.
  - `aLateProgressLineDoesNotUnpause`: pausar um `Running`, esperar o pid da primeira linha de `starts()` morrer (`QTRY_VERIFY` com `::kill(pid, 0) != 0`), então o status ainda é `Paused`.
  - `aResumeRightAfterAPauseStillCompletes`: fake solto, `download`, `pause(0)` e `resume(0)` em seguida (na janela em que a execução velha ainda termina) → `QTRY` status `Done`, com o arquivo na pasta de vídeos.
  - `aPausedOneStaysPausedAfterRestart`: pausar, destruir, criar outro `DownloadManager` → a linha 0 é `Paused`, `paused == 1`, `active() == 0`, e `starts()` não ganhou linha.
  - `clearingFinishedKeepsThePaused`: um `Paused` e um `Cancelled` → `clearFinished()` deixa só o `Paused`.
  - `removingOrCancellingAPausedOneDropsItsWork`: `remove()` de um pausado apaga `workPath`; noutro, `cancel()` de um pausado → `Cancelled` e a pasta some.
  - `pauseAllAndResumeAll`: 5 (4 correndo, 1 na fila) → `pauseAll()` → 5 `Paused`, `active() == 0`; um `download()` novo depois começa (`Running`); `resumeAll()` → `QTRY` 4 `Running` e 2 `Queued`, e os que voltaram primeiro são os mais antigos (o `resumeAll()` percorre `entries_`, que é do mais novo para o mais antigo, de trás para a frente).
  - `pauseRacingTheEndStaysConsistent`: fake solto, `download`, `pause(0)` em seguida → `QTRY` o status sai de `Running`/`Queued`; então ou é `Done` e o arquivo existe na pasta de vídeos, ou é `Paused` e a pasta de vídeos está vazia.
  - `runsCutByQuittingGoOnInTheirWork`: 4 correndo, guardar os `workPath`; destruir; novo `DownloadManager` → `QTRY` 4 `Running`, e os `<temp>` das novas linhas de `starts()` são os mesmos 4.
  - `aResumedOneGoesToTheFolderOfNow`: pausar; `setFolder(Videos, <tmp>/B)`; `resume`; `release()` → `Done` com o arquivo em `<tmp>/B`.
- [ ] **Passo 2:** rodar; falham (não compilam: `pause`, `Paused`, `workPath`).
- [ ] **Passo 3:** implementar. A pasta de trabalho passa a ser `<raiz>/downloads/<work>` (a raiz das Restrições globais). Pausar faz o que o `cancel()` faz com o motor (`cancelled_` e `ytdlp::cancel`), mas marca `Paused` e não apaga nada; o `finish()` distingue os dois pelo status da entrada.
- [ ] **Passo 4:** os testes passam; o `tst_ui_downloads` antigo também.
- [ ] **Passo 5:** commit `DownloadManager: pause and resume, from where it stopped`.

### Tarefa 4: imagens pela libcurl

**Arquivos:**
- Criar: `src/curlcerts.h`, `src/curlcerts.cpp` (o `useCertificates` que hoje está no `imagefetch.cpp`, movido), `src/filefetch.h`, `src/filefetch.cpp`, `tests/tst_filefetch.cpp`, `tests/httpstub.h` (o servidor de teste)
- Modificar: `src/imagefetch.cpp` (usa `curlcerts::use`; sai do `BLOCK:media` em `cmake/unity.cmake`), `src/linkname.h`, `src/linkname.cpp`, `src/ytdlpattempts.cpp` (o `outputTemplate()` usa `storageSafeName`), `src/downloadmanager.h`, `src/downloadmanager.cpp`, `CMakeLists.txt` (os arquivos novos), `tests/CMakeLists.txt` (`find_package(CURL CONFIG REQUIRED)`, `Qt6::Network`, `add_qt_test(filefetch …)`, os fontes novos no `downloadmanager` e no `AppTypes`, `CURL::libcurl` no `app_under_test` e no `AppTypes`), `tests/vcpkg.json` (`{"name": "curl", "default-features": false}`: os testes usam só http)
- Testar: `tests/tst_filefetch.cpp`, `tests/tst_linkname.cpp`, `tests/tst_downloadmanager.cpp`

**Interfaces:**
- Produz `curlcerts.h`: `namespace curlcerts { void use(CURL* curl); }` (os certificados do Android; nada fora dele).
- Produz `linkname.h`: `QString storageSafeName(QString name);` (troca `\/:*?"<>|` por `_`).
- Produz `filefetch.h`:

```cpp
namespace filefetch {
struct Progress {
  qint64 received = 0;  // In the part file, resumed bytes included.
  qint64 total = -1;    // -1 while unknown.
  double bytes_per_second = 0;
};
// Called on the fetching thread now and then; false stops the transfer.
using ProgressHandler = std::function<bool(const Progress&)>;
struct Result {
  QString error;         // Empty when it worked or was stopped.
  bool stopped = false;  // The handler said stop; the part file stays.
};
// Downloads url into part_path, appending to what it holds (an HTTP Range);
// a server that sends the whole file again starts the part over. Redirects
// followed, referer sent when valid. Blocks: for worker threads.
Result fetch(const QUrl& url, const QString& part_path, const QUrl& referer,
             const ProgressHandler& progress);
}  // namespace filefetch
```

- Produz em `DownloadManager` (privado): `enum class Engine { kYtDlp, kCurl };` em `Entry` e `Job`, escolhido no `add()`; `fetchCurl(const Job&)` ao lado do `fetch()` do yt-dlp (que vira `fetchYtDlp`). O `kExtRole` de uma imagem antes de salva é o sufixo do nome do link.
- `tests/httpstub.h`: `class HttpStub` sobre `QTcpServer` em `127.0.0.1`, com `QUrl url(QString path) const`, `void serve(QString path, QByteArray body, Options)` onde `Options` tem `bool ranges = true`, `bool length = true`, `int chunk_ms = 0` (manda em pedaços com pausa, para dar tempo de pausar), `int status = 200`; e `QList<QHash<QByteArray, QByteArray>> requests() const` (os cabeçalhos de cada pedido).

- [ ] **Passo 1: os testes que falham.**
  - `tst_linkname`: `storageSafeName("a:b?.jpg") == "a_b_.jpg"`.
  - `tst_filefetch` (o `fetch` numa `std::async`, e `QTRY_VERIFY` no futuro enquanto o `HttpStub` responde): `fetchesAFile` (o `.part` = o corpo de 200 KB); `resumesWithRange` (`.part` com os primeiros 1000 bytes certos → o pedido tem `Range: bytes=1000-`, o resultado = o corpo); `startsOverWhenRangeIsIgnored` (`ranges = false`, `.part` com 1000 bytes errados → o resultado = o corpo); `stopsWhenAsked` (o handler devolve `false` na primeira chamada → `stopped`, `error` vazio, o `.part` fica, menor que o corpo); `failsOn404` (`error` não vazio, `stopped == false`); `sendsTheReferer` (o pedido tem `Referer: https://site.test/`); `aFileOfUnknownSizeCompletes` (`length = false` → resultado = o corpo; todo `Progress::total` visto é `-1`).
  - `tst_downloadmanager`: `anImageGoesToPicturesByCurl` (`<stub>/a.jpg`, `setFolder(Pictures, <tmp>/P)` → `QTRY` `Done`, `<tmp>/P/a.jpg` = o corpo, `FakeYtDlp::starts()` vazio); `aGifGoesToVideos` (`/b.gif` → `<tmp>/V/b.gif`); `anImageAlreadyThereIsDone` (`<tmp>/P/a.jpg` já existe → `Done` e o stub não recebeu pedido); `anImagePausesAndResumes` (`chunk_ms = 50` → `pause(0)` com `Running` → `Paused`, um `.part` em `workPath(0)`; `resume(0)` → `Done`, e o último pedido do stub tem `Range`); `theSameImageTwiceEndsInOneFile` (dois `download()` do mesmo link → os dois `Done` com o mesmo `kFileRole`, e a pasta tem um arquivo só).
- [ ] **Passo 2:** rodar; falham (não compilam).
- [ ] **Passo 3:** implementar o `filefetch` com a libcurl: `CURLOPT_RESUME_FROM_LARGE` no tamanho do `.part`; a libcurl responde a um servidor que não aceitou o `Range` com `CURLE_RANGE_ERROR`: aí o `.part` é truncado e o pedido refeito uma vez do zero; o handler pelo `CURLOPT_XFERINFOFUNCTION` (no máximo a cada 500 ms, como o `kPostIntervalMs`); `FOLLOWLOCATION`, `NOSIGNAL`, `FAILONERROR` e `curlcerts::use` como no `imagefetch`. No `DownloadManager`, o `fetchCurl` monta o nome com `storageSafeName(linkFileName(page))`, olha antes se o destino já existe (`Done` direto), baixa para `<work>/<nome>.part`, e no fim move para a pasta (`QFile::rename`, ou copiar e apagar quando ela está em outro sistema de arquivos; numa thread de trabalho). O progresso usa o mesmo `progressText()` (tamanho e velocidade formatados com `QLocale().formattedDataSize`). O `referer` do `fetch` é `QUrl()` por enquanto: o campo `referer` da entrada só existe na `script-bridge`, e quem fizer a junção o passa aqui.
- [ ] **Passo 4:** os testes passam (`ctest -R 'filefetch|linkname|downloadmanager|ytdlpattempts'`).
- [ ] **Passo 5:** commit `Downloads: pictures through libcurl, resumable, into the pictures folder` (com o `imagefetch.cpp` fora do bloco).

### Tarefa 5: escolher a pasta pelo seletor do Android

**Arquivos:**
- Criar: `src/treepath.h`, `src/treepath.cpp`, `tests/tst_treepath.cpp`, `src/folderpicker.h`, `src/folderpicker.cpp`
- Modificar: `android/src/com/example/qtmediaplayer/TreePicker.java`, `src/downloadmanager.h`, `src/downloadmanager.cpp`, `CMakeLists.txt`, `tests/CMakeLists.txt` (`add_qt_test(treepath …)`, o `treepath` no `downloadmanager` e no `AppTypes`)
- Testar: `tests/tst_treepath.cpp`, `tests/tst_downloadmanager.cpp`

**Interfaces:**
- Produz `treepath.h`: `std::optional<QString> treeUriPath(const QString& tree_uri, const QString& storage_root);` (a pasta que o seletor deu, se ela está na memória interna).
- Produz em `DownloadManager`: `Q_INVOKABLE void chooseFolder(FolderKind kind);` (emite `folderChoiceAsked(kind)` e, no Android, abre o seletor por `folderpicker::pick(this, kind)`); `bool setFolderFromTree(FolderKind kind, const QString& tree_uri);` (`false` e o sinal `folderRefused()` fora da memória interna; senão `setFolder`); sinais `void folderChoiceAsked(DownloadManager::FolderKind kind);` e `void folderRefused();`.
- Produz `folderpicker.h`: `namespace folderpicker { void pick(DownloadManager* target, DownloadManager::FolderKind kind); }`, só com corpo no Android: abre o `TreePicker` com o extra `purpose` = `kind` e o `initial` no documento da pasta de agora (`primary:<caminho relativo>` do `com.android.externalstorage.documents`); registra (uma vez, como o `OpenWith`) o nativo `picked(int, String)` do `TreePicker`, que chama `target->setFolderFromTree` na thread da GUI (`QMetaObject::invokeMethod`, `Qt::QueuedConnection`, guardado num `QPointer`).
- `TreePicker.java`: `EXTRA_PURPOSE = "purpose"` (int, `-1` quando ausente). Com `purpose >= 0`: não pede permissão persistente e chama `private static native void picked(int purpose, String uri)` com o URI devolvido; sem ele, o comportamento de hoje (o lugar Termux).

- [ ] **Passo 1: os testes que falham.**
  - `tst_treepath`, com `storage_root = "/storage/emulated/0"`: `content://com.android.externalstorage.documents/tree/primary%3AMovies%2FIBH` → `"/storage/emulated/0/Movies/IBH"`; `…/tree/primary%3APictures` → `"/storage/emulated/0/Pictures"`; `…/tree/1234-5678%3ADCIM` (cartão SD) → `nullopt`; `content://com.termux.documents/tree/%2Fdata%2Fdata%2Fcom.termux%2Ffiles%2Fhome` → `nullopt`; `"not a uri"` → `nullopt`.
  - `tst_downloadmanager`: `aTreeOnTheInternalStorageIsTaken` (`setFolderFromTree(Pictures, <uri de primary:X>)` com o `storagePath()` do stub como raiz → `true`, `folderOf(Pictures)` termina em `/X`); `aTreeElsewhereIsRefused` (cartão SD → `false`, `QSignalSpy` em `folderRefused` conta 1, a pasta não muda); `choosingAsksForTheKind` (`chooseFolder(Videos)` → `folderChoiceAsked` com `Videos`).
- [ ] **Passo 2:** rodar; falham.
- [ ] **Passo 3:** implementar o `treeUriPath` (o segmento depois de `/tree/`, percent-decodificado, precisa começar com `primary:`) e o resto. O Java não tem teste de host: conferido no celular (Tarefa 8).
- [ ] **Passo 4:** os testes passam.
- [ ] **Passo 5:** commit `Downloads: the folders picked with Android's folder picker`.

### Tarefa 6: a aba Downloads com pausa

**Arquivos:**
- Modificar: `MediaPlayer/DownloadsView.qml`
- Testar: `tests/tst_ui_downloads.cpp`

**Interfaces:**
- Consome: `pause`, `resume`, `pauseAll`, `resumeAll`, `paused`, `active`, `maxRunning`, `videoFolderName`, `pictureFolderName`, `DownloadManager.Paused`.
- Produz (nomes para os testes de tela): `dlPause` (⏸ num `Queued`/`Running`), `dlResume` (▶ num `Paused`), `dlPauseAll` (cabeçalho), `menuPause`, `menuResume`.

- [ ] **Passo 1: os testes que falham** (com `FakeYtDlp` segurando, no lugar do cancelar logo do `Scene` de hoje, que continua para os testes antigos):
  - `thePauseButtonPausesIt`: tocar em `dlPause` do `dl0` → `QTRY` status `Paused`; `dlResume` visível, `dlPause` não.
  - `theResumeButtonTakesItUp`: num pausado, tocar em `dlResume` → `QTRY` status `Running`.
  - `pauseAllPausesEveryOne`: 2 correndo → `dlPauseAll` visível com "Pause all"; tocar → os 2 `Paused` e o botão diz "Resume all"; tocar de novo → `QTRY` os 2 `Running`.
  - `theMenuPausesAndResumes`: segurar um `Running` → `menuPause` visível, `menuResume` não; tocar → `Paused`; segurar de novo → `menuResume` visível, `menuRemove` visível; tocar em `menuResume` → `Running`.
  - `theCrossCancelsAPausedOne`: num pausado, tocar em `dlRemove` → `Cancelled`.
- [ ] **Passo 2:** rodar `ctest -R ui_downloads`; falham (os `objectName` não existem).
- [ ] **Passo 3:** implementar. Botões de texto como os de hoje: `⏸` e `▶` ao lado do `✕`; o `✕` cancela um ativo ou pausado, e tira da lista o resto; opacidade 0.55 também para `Paused`. Na vista Lista (um botão só): `↺` (falhou ou cancelado), `▶` (pausado), `⏸` (ativo), `✕` (salvo); cancelar um ativo fica no menu. O cabeçalho ganha o `dlPauseAll` ("⏸ Pause all" com algum ativo, "▶ Resume all" com pausados e nenhum ativo; escondido sem nenhum dos dois). O texto "Saved in %1, one at a time." vira `qsTr("Videos in %1, pictures in %2 · up to %3 at a time.")`. O comentário do topo do arquivo cita os nomes novos. `qmllint` sem achados na categoria compiler.
- [ ] **Passo 4:** os testes passam, os antigos também.
- [ ] **Passo 5:** commit `Downloads tab: pause, resume and pause all`.

### Tarefa 7: as pastas nas Configurações

**Arquivos:**
- Criar: `MediaPlayer/DownloadFolders.qml` (as duas linhas de pasta e o aviso de recusa; uma linha é um `component FolderRow: AbstractButton` no próprio arquivo, com o visual do `SettingsToggle`: rótulo, o nome da pasta à direita, o caminho embaixo), `tests/tst_ui_downloadfolders.cpp`
- Modificar: `MediaPlayer/SettingsPanel.qml` (a seção Downloads: o subtítulo da qualidade vira `qsTr("Up to %1 at a time.").arg(root.downloads.maxRunning)`, e o `DownloadFolders` entra embaixo dela), `MediaPlayer/CMakeLists.txt` (`QML_FILES`), `tests/CMakeLists.txt` (`add_ui_test(downloadfolders)`)
- Testar: `tests/tst_ui_downloadfolders.cpp`

**Interfaces:**
- Consome: `chooseFolder`, `folderChoiceAsked`, `folderRefused`, `setFolder`, `setFolderFromTree`, as propriedades de pasta.
- Produz: `DownloadFolders` com `required property DownloadManager downloads`; `objectName`s `folderVideos`, `folderPictures`, `folderRefused` (o aviso `qsTr("Pick a folder in the phone's own storage.")`, que aparece com o sinal e some no próximo toque numa linha).

- [ ] **Passo 1: os testes que falham.**
  - `tappingARowAsksForItsFolder`: tocar em `folderPictures` → `QSignalSpy` em `folderChoiceAsked` com `Pictures`.
  - `aNewFolderShowsItsName`: `setFolder(Videos, <tmp>/Clips)` → `QTRY` o texto de `folderVideos` contém "Clips".
  - `aFolderElsewhereIsRefused`: `setFolderFromTree(Videos, <cartão SD>)` → `QTRY` `folderRefused` visível; tocar em `folderVideos` → some.
- [ ] **Passo 2:** rodar `ctest -R ui_downloadfolders`; falham.
- [ ] **Passo 3:** implementar; `qmllint` limpo.
- [ ] **Passo 4:** os testes passam.
- [ ] **Passo 5:** commit `Settings: where videos and pictures are saved`.

### Tarefa 8: documentação e conferência completa

**Arquivos:**
- Modificar: `src/CLAUDE.md` (a seção dos downloads: 4 threads, pausa e a pasta de trabalho, os dois motores, as pastas no QSettings, o `TreePicker` com `purpose`), `CLAUDE.md` (onde disser "um por vez" ou `Download`), `TODO.md` (em "Testar no celular": a lista abaixo), o comentário de topo do `downloadmanager.h` ("One download at a time…")

- [ ] **Passo 1:** documentação acima; commit `Docs: parallel downloads, pause and the folders`.
- [ ] **Passo 2:** formato e clangd: `git ls-files -co --exclude-standard '*.cpp' '*.h' | xargs clang-format --dry-run --Werror` sem saída; `clangd --check=<file> --check-locations=false` sem diagnóstico em cada arquivo C++ novo ou mexido (o compile database vem do build do passo 4).
- [ ] **Passo 3 (com o OK do usuário):** push da branch e os testes na nuvem: `git push -u origin downloads-parallel`, `gh workflow run tests.yml --ref downloads-parallel` e `gh workflow run build-apk.yml --ref downloads-parallel`; `gh run list -w Tests -b downloads-parallel` até `success` (o Tests e o Build APK verdes; o passo `all_qmllint` do Build APK lido).
- [ ] **Passo 4 (com o OK do usuário: instala no celular):** `./buildApk.py -C -j2` a partir da worktree (nativo; confira antes o `MemAvailable` e as proteções contra o Android matar o Termux). Esperado: as verificações sem achados, e o APK instalado e aberto.
- [ ] **Passo 5: no celular, com o usuário:** um link do YouTube e uma imagem direta baixando juntos; 5 links (4 correm, 1 espera); pausar no meio, fechar o app, abrir, continuar (o arquivo termina sem recomeçar); "Pause all"/"Resume all"; nas Configurações, escolher uma pasta nova em Movies pelo seletor (o `Download` raiz não aparece, o cartão SD é recusado com o aviso); um GIF direto vai para "Vídeos e GIFs", um JPG para "Imagens".
- [ ] **Passo 6:** avisar a sessão da `script-bridge` (ListAgents, "Freememory e continuação do agente" ou a que estiver nela) que a branch tem commits, e que o `case DownloadManager::Paused: return "queued"` entra no `jobStatus()` de quem fizer o merge por último.
