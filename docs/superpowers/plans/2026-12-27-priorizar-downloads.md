# Priorizar downloads Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** O OwlView ganha três coisas:
- abrir o gallery-dl e o yt-dlp pelo `owl::async::process`, da owl-stl 0.43.0;
- um combo de downloads por vez, de 1 a 6;
- o modo "Priorizar downloads", que solta o resto do app e abre Pythons conforme a memória livre, até 6.

No GitHub, as bibliotecas compilam antes do app e ficam em cache.

**Architecture:**
- **As decisões são funções puras, testadas sozinhas:**
  - os comandos e ambientes dos Pythons (`pythonlaunch`);
  - a regra da memória (`PriorityRule`);
  - o limite por site (`SiteLimits`);
  - a memória livre (`freememory`).
- **O `DownloadManager`** cria 6 threads de leitura e 6 de download uma vez só. Cada thread confere, sob o `mutex_`, o limite que vale na hora: no modo normal, o do combo; no modo, o da regra. Uma thread `rush` lê a memória a cada segundo enquanto o modo roda.
- **O QML só mostra e repassa:** a aba Downloads, as Configurações, a tela do modo, e o `UiMain`, que solta o player, o cache de miniaturas, a varredura e as conversões.

**Tech Stack:** C++23, Qt 6.12 (Quick, Test), Kotlin (só caminhos e JNI), owl-stl 0.43.0 (`owl::async::process`), GitHub Actions.

**Spec:** `docs/superpowers/specs/2026-12-27-priorizar-downloads-design.md` (este branch). Depende do plano da owl-stl, `~/.cache/wt/owl-stl-process/docs/superpowers/plans/2026-12-27-owl-async-process.md`: o PR dele precisa estar no main da owl-stl.

## Global Constraints

- Worktree `~/.cache/wt/OwlView-downloads`, branch `claude/priorizar-downloads`.
- **As regras do `CLAUDE.md` e do `src/CLAUDE.md` do OwlView:**
  - teste antes do código;
  - threads só do `owl::async`, com nome, `Busy` e `heartbeat()`;
  - dados partilhados sob `owl::core::Mutex` com `OWL_GUARDED_BY`;
  - todo modal é um `DrawModal`;
  - QML tipado, com a decisão em C++;
  - o lado Android só em Kotlin; um método chamado pelo JNI é `@JvmStatic`, e o `cmake/jni_check.py` confere os nomes;
  - nada gravado em disco na thread da GUI;
  - log pelo `owl::core::applog`.
- **Todo commit que muda o app sobe o patch do `VERSION`.**
- **Textos novos:** em inglês, com `qsTr`/`tr`, e a tradução no `i18n/qtmediaplayer_pt_BR.ts` pelo lupdate, como o `CLAUDE.md` manda. As traduções fixadas pelo desenho:

| Inglês | Português |
|---|---|
| "Prioritize downloads" | "Priorizar downloads" |
| "The app will be unusable until it finishes." | "O app vai ficar inutilizável até o término." |
| "Downloads at a time" | "Downloads ao mesmo tempo" |
| "%1 at a time" | "%1 por vez" |
| "Downloading everything" | "Baixando tudo" |
| "All downloaded" | "Tudo baixado" |
| "Downloaded, with %n failure(s)" | "Baixado, com %n falha(s)" |
| "Stopped" | "Parado" |
| "You can leave the app: it goes on." | "Pode sair do app: continua." |
| "%1 of %2 · %3 left" | "%1 de %2 · faltam %3" |
| "%1 free · ~%2 per Python" | "%1 livres · ~%2 por Python" |
| "gallery-dl: %1 open" / "yt-dlp: %1 open" | "gallery-dl: %1 abertos" / "yt-dlp: %1 abertos" |

- **Números fixos do desenho:**
  - teto de **6** Pythons;
  - folga de **256 MB** (`256LL << 20`);
  - um Python conta como medido aos **3 s** ou no fim;
  - a memória é lida a cada **1 s**, e uma thread sem vaga confere de novo a cada **2 s**;
  - o combo vai de **1 a 6**, com padrão **2**;
  - as leituras de post são **2** no modo normal;
  - transferências sem Python e leituras pela API do rule34: até **6** por etapa no modo.
- Estilo Google e `clangd --check` limpo em todo arquivo C++ novo ou mudado. A lista de arquivos (`docs/file-index.md` e `.pt-BR.md`) é refeita quando um arquivo entra ou sai.
- **Testes só na nuvem:**
  - `gh workflow run tests.yml --ref claude/priorizar-downloads` e leia a execução;
  - `gh workflow run build-apk.yml --ref claude/priorizar-downloads` para o APK;
  - pergunte antes do primeiro push do branch.
- Commits em português, com `git -c user.name=Claude -c user.email=noreply@anthropic.com commit …`.

## Review Focus

1. **O yt-dlp do YouTube na segunda tentativa** precisa achar o QuickJS: `--js-runtimes quickjs:<nativeLibraryDir>/libqjs.so` vai em todo comando Android, e não só na primeira tentativa. Teste: `ytDlpSpecAndroid` (Task 2).
2. **Descer o combo com downloads rodando:** nenhum é interrompido, e o próximo espera o número baixar. Teste: `lowerMaxRunningKeepsRunning` (Task 4).
3. **Pausar e cancelar no meio do modo:** um pausado não volta sozinho para a fila, e um cancelado não é reaberto pela recusa por excesso. Teste: `pauseDuringRushStaysPaused` (Task 7).
4. **Fechar o app no meio do modo:** a próxima execução segue no ritmo normal, sem o modo e sem threads em nice 0. Teste: `rushIsNotKept` (Task 7).
5. **O app fora da tela no modo:** o serviço continua com a notificação. Uma interrupção do Android pelo `onTimeout` termina o modo como um Parar, com o motivo. Teste: `serviceTimeoutStopsRush` (Task 7).

---

### Task 1: A owl-stl 0.43.0 e as bibliotecas antes do app no GitHub

**Files:**
- Modify: `cmake/owl.cmake` (`OWL_STL_COMMIT` = o commit do merge do PR da owl-stl; `OWL_STL_VERSION 0.43.0`)
- Modify: `.github/workflows/build-apk.yml`
- Modify: `VERSION`

**Decisões para o `build-apk.yml`:**
- **Passo "Configure (preset …)":** passa a se chamar "Configure, and the owl-stl and vkl libraries (.a)".
- **Antes dele, um cache novo** (`actions/cache/restore@v6`):
  - `path`: `build/ownlibs/build-ci`;
  - `key`: `ownlibs-${{ env.PRESET }}-ndk${{ env.NDK_VERSION }}-clang${{ env.LLVM_MAJOR }}-${{ hashFiles('cmake/owl.cmake', 'cmake/ownlibs/**', '.github/vcpkg-commit') }}`;
  - `restore-keys`: o mesmo prefixo sem o hash. O `key.txt` do `owl_import_ownlibs()` decide se recompila, e o ccache cobre o resto.
- **Depois do configure, um passo novo** "The libraries: yt-dlp and gallery-dl (make)":
  - comando: `cmake --build --preset "$PRESET" --target ytdlp_zipapp gallerydl_zip`;
  - antes dele, um cache de `build/build-ci/ytdlp` e `build/build-ci/gallerydl`, com `key` `pylibs-${{ env.PRESET }}-${{ github.run_id }}` e `restore-keys` `pylibs-${{ env.PRESET }}-`. Os dois scripts só rodam o make quando o commit da ref muda.
- **Os dois caches** são salvos com `actions/cache/save@v6` e `if: always()`, e os antigos são podados com `.github/prune-caches.sh`, como o do ccache.
- **Depois disso, o "Build the APK…"** como hoje.

- [ ] **Step 1: Fixar a owl-stl do merge.** Troque o `cmake/owl.cmake`, suba o `VERSION` e faça o commit: `owl-stl 0.43.0: o owl::async::process`.
- [ ] **Step 2: O workflow.** Mude o `build-apk.yml` como acima e faça o commit: `Build APK: as bibliotecas antes do app, em cache`.
- [ ] **Step 3: Duas execuções na nuvem.** Rode `gh workflow run build-apk.yml --ref claude/priorizar-downloads` duas vezes, uma depois da outra.
  - Esperado na 1ª: tudo verde, com os passos na ordem configure → bibliotecas → APK.
  - Esperado na 2ª: o log do configure diz `owl-stl and vkl: … (their .a files, unchanged)`, e o passo das bibliotecas não chama o `make`. O log dos scripts diz que o commit não mudou.
- [ ] **Step 4: Os testes na nuvem.** Rode `gh workflow run tests.yml --ref claude/priorizar-downloads`. Esperado: tudo verde, inclusive o `tst_owlprocess`.

### Task 2: Os comandos dos Pythons (`pythonlaunch`)

**Files:**
- Create: `src/connection/python/pythonlaunch.h`, `src/connection/python/pythonlaunch.cpp`
- Create: `android/src/com/rocha/owlview/PythonPaths.kt`
- Modify: o `CMakeLists.txt` do app (os fontes) e `tests/CMakeLists.txt` (`add_qt_test(pythonlaunch ${APP_SRC}/connection/python/pythonlaunch.h ${APP_SRC}/connection/python/pythonlaunch.cpp)`)
- Test: `tests/tst_pythonlaunch.cpp`

**Interfaces** (`namespace owl::connection::python`):
- `struct PythonPaths { QString nativeLibraryDir; QString noBackupFilesDir; QString cacheDir; };`
- `inline constexpr char kYtDlpName[] = "yt-dlp";` e `inline constexpr char kGalleryDlName[] = "gallery-dl";`: os nomes no registro do `owl::async::process`.
- `owl::async::process_spec ytDlpSpec(const PythonPaths& paths, const QStringList& options, const QUrl& url, const QString& id);`
  - `program`: `<nativeLibraryDir>/libpython.so`;
  - `args`, na ordem do comando que o youtubedl-android 0.18.1 monta hoje (`buildCommand()` = as opções dele, depois o `customCommandList`, onde o `ytdlp.cpp` põe as do app pelo `addCommands`, depois o link):
    1. `<noBackupFilesDir>/youtubedl-android/yt-dlp/yt-dlp`;
    2. `--no-cache-dir`, sempre: o `hasOption("--cache-dir")` da biblioteca só olhava as opções dela, nunca as do app;
    3. `--js-runtimes`, `quickjs:<nativeLibraryDir>/libqjs.so`, `--ffmpeg-location`, `<nativeLibraryDir>/libffmpeg.so`;
    4. as `options`;
    5. o `url` em `FullyEncoded`.
    No yt-dlp vale a última de cada opção, então uma opção do app vence a da biblioteca, como hoje.
  - `env`, sobrescritas por cima do ambiente do app (o `process_spec.env` da owl-stl), com `P = <noBackupFilesDir>/youtubedl-android/packages`:
    - `LD_LIBRARY_PATH=P/python/usr/lib:P/ffmpeg/usr/lib:P/aria2c/usr/lib`
    - `SSL_CERT_FILE=P/python/usr/etc/tls/cert.pem`
    - `PATH=<o PATH do app>:<nativeLibraryDir>`
    - `PYTHONHOME=P/python/usr`
    - `HOME=P/python/usr`
    - `TMPDIR=<cacheDir>`
  - `name`: `kYtDlpName`; `merge_err` falso.
- `owl::async::process_spec galleryDlSpec(const PythonPaths& paths, const QString& zip, const QStringList& args, const QString& id);`
  - `program`: `<nativeLibraryDir>/libpython.so`;
  - `args`: `-m`, `gallery_dl`, depois as `args`;
  - `env`, sobrescritas por cima do ambiente do app, com `H = <noBackupFilesDir>/` + `OWL_PYTHON_HOME` (`src/core/pathaddresses.h`):
    - `LD_LIBRARY_PATH=H` + `OWL_PREFIX_LIBRARIES`
    - `SSL_CERT_FILE=H` + `OWL_PREFIX_CA_BUNDLE`
    - `PYTHONHOME=H`
    - `HOME=H`
    - `TMPDIR=<cacheDir>`
    - `PYTHONPATH=<zip>`
  - `name`: `kGalleryDlName`; `merge_err` verdadeiro, como o `redirectErrorStream(true)` de hoje.
- `PythonPaths pythonPaths();` Só no Android: chama `PythonPaths.of(context)` pelo JNI uma vez e guarda o resultado.
- Kotlin `object PythonPaths { @JvmStatic fun of(context: Context): Array<String> }`: devolve `[nativeLibraryDir, noBackupFilesDir, cacheDir]`, em caminhos absolutos.

- [ ] **Step 1: Escrever o teste que falha.** O `tst_pythonlaunch.cpp` tem `ytDlpSpecAndroid` e `galleryDlSpecAndroid`.
  - Eles comparam o `program` e os `args` inteiros, e as chaves sobrescritas do `env`, com os valores acima.
  - Os dados: `PythonPaths{"/lib", "/nb", "/cache"}`, `options {"-f", "best"}`, `url https://x.test/v?a=b c`, `id "7"` e `zip "/nb/g.zip"`.
  - O `env` não tem `clear_env`. O `PATH` sobrescrito é o `qgetenv("PATH")` do teste mais `:/lib`.
- [ ] **Step 2: Rodar na nuvem e ver falhar.** Faça o push e rode `gh workflow run tests.yml --ref claude/priorizar-downloads`. Esperado: o `tst_pythonlaunch` falha ao compilar.
- [ ] **Step 3: Implementar** o `pythonlaunch` e o `PythonPaths.kt`.
- [ ] **Step 4: Rodar na nuvem e ver passar.** Esperado: o `tst_pythonlaunch` passa.
- [ ] **Step 5: Commit**, com o `VERSION`: `Os comandos do yt-dlp e do gallery-dl, montados no C++`.

### Task 3: O gallery-dl e o yt-dlp pelo `owl::async::process`

**Files:**
- Modify: `src/connection/gallery/gallerydl.cpp` (`run` e `cancel`), `src/connection/web/ytdlp.cpp` (`run` e `cancel`, e o `registerNatives` do `YtDlpLines` sai)
- Modify: `android/src/com/rocha/owlview/GalleryDl.kt`
  - saem o `run`, o `cancel`, o `processes` e o `stopped`;
  - fica a cópia do zip, num `@JvmStatic fun zip(context: Context): String` que devolve o caminho dele.
- Delete: `android/src/com/rocha/owlview/YtDlpLines.kt`
- Test: `tests/tst_gallerydl.cpp`, `tests/tst_downloadmanager.cpp` (os que existem continuam passando) e um caso novo em cada.

**Interfaces:**
- Consumes: `ytDlpSpec`, `galleryDlSpec`, `pythonPaths()` (Task 2); `owl::async::run_process`, `cancel_process` e `processes` (owl-stl 0.43.0).
- **Produces:** as assinaturas públicas do `ytdlp::run`/`cancel` e do `gallerydl::run`/`cancel` não mudam.
  - O `process_id` delas vira o `process_spec.id`.
  - No `ytdlp::run`, o `LineHandler` recebe as linhas do stdout.
  - O `Run.error` recebe o stderr sempre que `exit_code > 0`, como o `YoutubeDLException(err)` de hoje. A exceção do `--dump-json` da biblioteca nunca valia, porque ela só olhava as opções dela.
  - Com `cancelled`, vale o que a API já diz: o erro não tem sentido.
- **Fora do Android,** o `QProcess` dos dois sai:
  - o yt-dlp vira `run_process` com `program "yt-dlp"`, as `options` e o `url`, e o `env` vazio;
  - o gallery-dl vira `run_process` com o programa e os argumentos que o ramo do `QProcess` usa hoje, e o `merge_err` verdadeiro.

- **Um cancelamento por execução:** o `DownloadManager::stopProcess(run)` passa a chamar `owl::async::cancel_process(processId(run))` uma vez só, no lugar do `ytdlp::cancel` mais `gallerydl::cancel`. Os dois chamariam o mesmo registro, e o segundo podia deixar guardado um cancelamento que mata a próxima execução de mesmo id (a leitura passa o `job.run` ao download).

- [ ] **Step 1: Escrever os testes que falham.**
  - `tst_downloadmanager::pauseResumeGoesOn`: com o `FakeYtDlp` segurando, `pause(row)` e depois `resume(row)`. Depois do `release()`, a entrada chega a `Done`, e o `FakeYtDlp` mostra 2 inícios.
  - `tst_downloadmanager::runShowsInProcesses`: com o `FakeYtDlp` segurando, um `download()` aparece em `owl::async::processes()` com `name == "yt-dlp"` enquanto roda. Um `cancel(row)` o tira da lista, com `QTRY_VERIFY`.
  - `tst_gallerydl::cancelEndsRun`: um gallery-dl falso no `PATH` (um `sh` que dorme, no molde do `tests/fakeytdlp.h`) termina antes de 5 s depois do `cancel`.
- [ ] **Step 2: Rodar na nuvem e ver falhar.**
- [ ] **Step 3: Implementar.**
- [ ] **Step 4: Rodar na nuvem e ver passar.** Esperado: o `Tests` verde, inclusive todos os testes que já existiam do `DownloadManager` e do gallery-dl. O `Build APK` verde também, e o `cmake/jni_check.py` não acusa nome sumido.
- [ ] **Step 5: Conferir no celular,** com a permissão do usuário para instalar.
  - Instale com `native maestro B -g -B`.
  - Baixe um vídeo do YouTube e um post de board. Os dois terminam.
  - O log mostra o yt-dlp e o gallery-dl abertos pelo C++.
  - Um Cancelar no meio não deixa `libpython.so` nem `libqjs.so` vivos: confira com `adb shell ps -A | grep -E 'libpython|libqjs'`.
- [ ] **Step 6: Commit**, com o `VERSION`: `yt-dlp e gallery-dl abertos pelo owl::async::process`.

### Task 4: Downloads por vez: o limite no `DownloadManager`

**Files:**
- Modify: `src/core/threadpriority.h`, `src/jobs/downloadmanager.h`, `src/jobs/downloadmanager.cpp`
- Test: `tests/tst_downloadmanager.cpp`

**Interfaces:**
- **`threadpriority.h`:**
  - `inline constexpr int kBackgroundNice = 10;` e `inline constexpr int kNormalNice = 0;`
  - `inline void setThisThreadNice(int nice);`
  - O `lowerThisThread()` passa a chamar `setThisThreadNice(kBackgroundNice)`.
- **`DownloadManager`:**
  - Constantes: `static constexpr int kMinRunning = 1, kMaxChoice = 6, kDefaultRunning = 2, kThreadsPerStage = 6;`. O `kMaxRunning` sai, e os testes passam a usar o `kDefaultRunning`. O `kMaxIdentifying = 2` fica.
  - `Q_PROPERTY(int maxRunning READ maxRunning WRITE setMaxRunning NOTIFY maxRunningChanged FINAL)`, com `void setMaxRunning(int count)`:
    - limita o valor a `[kMinRunning, kMaxChoice]`;
    - grava em `downloads/maxRunning` no `QSettings`;
    - chama `wake_.wakeAll()`.
- **As threads:** o construtor cria `kThreadsPerStage` de cada etapa. No `run(stage)`, a busca por um trabalho livre só pega um se `mayTake(job)` deixa: `bool mayTake(const Job& job) const`, com o `mutex_` preso.
  - No modo normal, os rodando daquela etapa ficam abaixo de `kMaxIdentifying`, na leitura, ou de `max_running_`, no download.
  - A contagem por etapa vem de um `std::array<int, 2> taking_` sob o `mutex_`. Ele sobe quando a thread pega um trabalho e desce no `finishRun` ou no repasse da leitura.

- [ ] **Step 1: Escrever os testes que falham.**
  - `maxRunningDefaultsToTwo`: num `QSettings` limpo, `maxRunning` é 2.
  - `raiseMaxRunningStartsWaiting`: 5 downloads com o `FakeYtDlp` segurando dão 2 `Running`. Depois de `setMaxRunning(4)`, `QTRY_COMPARE` dá 4 `Running`.
  - `lowerMaxRunningKeepsRunning`: com 4 rodando, `setMaxRunning(1)` deixa os 4 `Running` (nenhum muda para `Queued` nem `Paused`). Depois do `release()`, todos terminam, e o `FakeYtDlp` nunca mostra mais de 1 início depois da troca: confira as `starts()` depois da 4ª.
  - `maxRunningIsKept`: o valor 3 volta num `DownloadManager` novo.
  - `maxRunningIsClamped`: 0 vira 1, e 9 vira 6.
  - O `twoDownloadAtOnce` existente continua passando.
- [ ] **Step 2: Rodar na nuvem e ver falhar.**
- [ ] **Step 3: Implementar.**
- [ ] **Step 4: Rodar na nuvem e ver passar.**
- [ ] **Step 5: Commit**, com o `VERSION`: `Downloads por vez: de 1 a 6, guardado`.

### Task 5: Os dois combos

**Files:**
- Create: `qml/ui/widgets/SmoothCombo.qml` e `qml/ui/settings/SettingsCombo.qml`.
  - São cópias de `owl-stl/src/external/qt/ui/controls/widgets/SmoothCombo.qml` e `…/settings/SettingsCombo.qml`, no commit fixado na Task 1.
  - Só três coisas mudam: os imports passam a ser os de `qml/ui/widgets/SmoothMenu.qml` (`QtQuick`, `QtQuick.Controls.Material`, `Config`, `io.qt.filenameprovider`), todo `Theme.` vira `Config.`, e o caminho do `chevron-down.svg` passa a ser o do OwlView.
  - No topo de cada uma, um comentário diz que ela é a cópia do arquivo da owl-stl e que uma correção vai aos dois.
- Modify: `qml/ui/CMakeLists.txt` (os dois arquivos), `qml/ui/drawers/DownloadsView.qml`, `qml/ui/settings/SettingsPanel.qml`, `i18n/qtmediaplayer_pt_BR.ts`
- Test: `tests/tst_ui_downloads.cpp` e um teste das Configurações de downloads. Use o teste de tela que carrega o `SettingsPanel`, se houver um; se não, crie `tests/tst_ui_downloadsettings.cpp`, no molde do `tst_ui_tagscansettings.cpp`.

**Interfaces:**
- **Aba Downloads:** um `SmoothCombo` com `objectName: "dlMaxRunning"` no cabeçalho, ao lado do "Pausar tudo".
  - `model`: `[1..6].map(n => qsTr("%1 at a time").arg(n))`;
  - `currentIndex: root.downloads.maxRunning - 1`;
  - `onActivated: (i) => root.downloads.maxRunning = i + 1`, com o `follow()` do `SettingsCombo` para voltar ao binding;
  - some com `root.downloads.prioritized`, que vem da Task 7. Até lá, o binding é só `visible: true`.
- **Configurações > Downloads:** um `SettingsCombo` com `objectName: "downloadsMaxRunning"`, logo abaixo da Qualidade.
  - `label: qsTr("Downloads at a time")`;
  - `options: ["1","2","3","4","5","6"]`;
  - `current: root.downloads.maxRunning - 1`;
  - `onPicked: (i) => root.downloads.maxRunning = i + 1`.
  - A Qualidade perde o `subtitle` "Up to %1 at a time.".

- [ ] **Step 1: Escrever os testes que falham.**
  - `tst_ui_downloads::comboShowsAndSets`: `dlMaxRunning-value` mostra "2 at a time". Depois de um toque no combo e um toque em `dlMaxRunning-3`, `downloads.maxRunning == 4`.
  - Teste das Configurações: `downloadsMaxRunning-combo` mostra "2". Escolher `downloadsMaxRunning-combo-5` dá `maxRunning == 6`, e a aba Downloads, carregada com o mesmo manager, mostra "6 at a time".
- [ ] **Step 2: Rodar na nuvem e ver falhar.**
- [ ] **Step 3: Implementar,** com o lupdate.
- [ ] **Step 4: Rodar na nuvem e ver passar.** O `qmllint` do build não acusa tipo desconhecido.
- [ ] **Step 5: Commit**, com o `VERSION`: `O combo de downloads por vez, na aba e nas Configurações`.

### Task 6: A regra, o limite por site e a memória livre

**Files:**
- Create: `src/jobs/priorityrule.h`, `src/jobs/priorityrule.cpp`, `src/jobs/sitelimits.h`, `src/jobs/sitelimits.cpp`, `src/core/freememory.h`, `src/core/freememory.cpp`
- Modify: `android/src/com/rocha/owlview/DeviceInfo.kt` (`@JvmStatic fun memoryNow(context: Context): LongArray`, que devolve `[availMem, threshold]` do `ActivityManager.MemoryInfo`), o `CMakeLists.txt` do app e `tests/CMakeLists.txt`
- Test: `tests/tst_priorityrule.cpp`, `tests/tst_sitelimits.cpp`, `tests/tst_freememory.cpp`

**Interfaces:**
- **`owl::jobs`, em `priorityrule.h`:**
  - `enum class PythonKind { kGalleryDl, kYtDlp };`
  - `inline constexpr int kPythonCap = 6;`, `inline constexpr qint64 kMarginBytes = 256LL << 20;` e `inline constexpr std::chrono::seconds kMeasuredAfter{3};`
  - `struct RushSample { qint64 available = 0; qint64 threshold = 0; std::array<qint64, 2> weight{}; std::array<int, 2> running{}; std::array<int, 2> young{}; };`, indexada por `PythonKind`. Um `weight` 0 quer dizer ainda não medido; `young` são os que rodam há menos de `kMeasuredAfter`.
  - `enum class Verdict { kOpen, kWaitCap, kWaitMeasure, kWaitMemory };`
  - `qint64 freeBytes(const RushSample& s);`: `available − threshold − kMarginBytes − Σ_k young[k] × (weight[k] ? weight[k] : max(weight))`.
  - `Verdict mayOpen(const RushSample& s, PythonKind kind);`, em ordem:
    1. com 6 ou mais rodando (somando os tipos), `kWaitCap`;
    2. com `weight[kind] == 0`: `kOpen` se não há nenhum daquele tipo rodando, senão `kWaitMeasure`;
    3. senão, `freeBytes(s) >= weight[kind]` dá `kOpen`, e o contrário dá `kWaitMemory`.
- **`owl::jobs`, em `sitelimits.h`:**
  - `class SiteLimits` com `int limitOf(const QString& host) const;` (6 sem registro), `bool allows(const QString& host, int openForHost) const;`, `void refused(const QString& host, int openForHost);` e `void clear();`.
  - O `refused` só baixa: o limite vira `max(1, openForHost / 2)`.
  - `bool isRefusal(const QString& error);`, sem diferenciar maiúsculas: verdadeiro com `HTTP Error 429`, `429 Too Many Requests`, `Too Many Requests`, `returned error: 429`, ou `cloudflare` junto com `challenge`.
- **`owl::core`, em `freememory.h`:**
  - `struct MemoryNow { qint64 available = 0; qint64 threshold = 0; };`
  - `MemoryNow memoryNow();`: no Android vem do `DeviceInfo.memoryNow` pelo JNI; fora dele, o `MemAvailable` do `/proc/meminfo`, com `threshold` 0.
  - `qint64 memAvailableFromMeminfo(std::string_view meminfo);`: o valor em kB × 1024, e 0 sem a linha.
  - `bool isMemoryLimiterExit(int reason, const QString& description);`: verdadeiro com `reason == 17` (`REASON_MEMORY_LIMITER`, na 37.2), ou com `reason == 13` (`REASON_OTHER`) e `MemoryLimiter` na descrição (na 37 e na 37.1; skill `android-37`).
  - `QString lastMemoryLimiterExit();`: no Android, lê a última saída pelo `DeviceInfo.lastExit(context): Array<String>` (`[reason, description]`, do `ActivityManager.getHistoricalProcessExitReasons(packageName, 0, 1)`). Devolve a descrição quando o `isMemoryLimiterExit` diz que sim, e vazio no resto (e fora do Android).

- [ ] **Step 1: Escrever os testes que falham,** com os valores exatos. Use MB = `1LL << 20`.
  - `firstOfKindOpensAlone`: `weight{}`, nenhum rodando, dá `kOpen`, mesmo com `available` 0.
  - `secondWaitsMeasure`: `weight{0,0}` e `running{1,0}` dão `kWaitMeasure` para gallery-dl.
  - `capOfSix`: `running{4,2}` dá `kWaitCap`.
  - `memoryDecides`: `available` 2048 MB, `threshold` 400 MB, `weight{180 MB,0}`, `running{3,0}`, `young{0,0}` dão `kOpen`, porque 2048 − 400 − 256 = 1392 ≥ 180. Com `available` 700 MB, dão `kWaitMemory`, porque 44 < 180.
  - `youngCountAgainst`: `available` 1000, `threshold` 400, `weight{180,0}`, `running{2,0}`, `young{2,0}` (em MB): 1000 − 400 − 256 − 360 = −16 dá `kWaitMemory`.
  - `mixedUsesOwnWeight`: `weight{180 MB, 400 MB}`, com o livre em 300 MB: gallery-dl dá `kOpen`, e yt-dlp dá `kWaitMemory`.
  - `SiteLimits`:
    - `limitOf("a")` dá 6;
    - `refused("a", 4)` dá 2; depois, `refused("a", 1)` dá 1;
    - `refused("a", 6)` depois disso continua 1, porque o limite só baixa;
    - `allows("a", 1)` é falso; `allows("b", 5)` é verdadeiro;
    - `clear()` volta tudo a 6.
  - `isRefusal`: as quatro mensagens reais abaixo dão verdadeiro, e `HTTP Error 404: Not Found` dá falso.
    - `ERROR: [youtube] x: Unable to download webpage: HTTP Error 429: Too Many Requests`
    - `HttpError: '429 Too Many Requests' for 'https://x.test/'`
    - `The requested URL returned error: 429`
    - `Cloudflare challenge`
  - `memAvailable`: `"MemTotal: 5600000 kB\nMemAvailable:   2100000 kB\n"` dá `2100000LL * 1024`, e `""` dá 0.
  - `memoryLimiterExit`: `(17, "")` dá verdadeiro; `(13, "MemoryLimiter:AnonSwap")` dá verdadeiro; `(13, "crash")` e `(3, "MemoryLimiter")` dão falso.
- [ ] **Step 2: Rodar na nuvem e ver falhar.**
- [ ] **Step 3: Implementar.**
- [ ] **Step 4: Rodar na nuvem e ver passar.**
- [ ] **Step 5: Commit**, com o `VERSION`: `Priorizar downloads: a regra da memória e o limite por site`.

### Task 7: O modo no `DownloadManager`

**Files:**
- Modify: `src/jobs/downloadmanager.h`, `src/jobs/downloadmanager.cpp`, `android/src/com/rocha/owlview/DownloadService.kt`
- Test: `tests/tst_downloadmanager.cpp`

**Interfaces:**
- Consumes: `mayOpen`, `RushSample`, `SiteLimits`, `isRefusal` e `memoryNow` (Task 6); `owl::async::processes()`; `setThisThreadNice` (Task 4); `kYtDlpName` e `kGalleryDlName` (Task 2).
- **Produces** (QML):
  - `enum RushStage { RushIdle, Rushing, RushFinished, RushStopped }`, com `Q_ENUM`;
  - propriedades só de leitura, todas com `NOTIFY rushChanged`:
    - `RushStage rushStage`;
    - `bool prioritized` (`rushStage == Rushing`);
    - `int rushTotal`, `int rushDone` e `int rushFailed`;
    - `double rushLeftMs` (-1 desconhecido);
    - `int galleryDlOpen` e `int ytDlpOpen`;
    - `qint64 freeBytes`, `qint64 galleryDlBytes` e `qint64 ytDlpBytes`;
    - `bool rushTimedOut`.
  - `Q_INVOKABLE void prioritize()`:
    - faz `resumeAll()`;
    - `rushTotal` vira o número de ativos;
    - o estágio vira `Rushing`;
    - abre a thread `rush`.
  - `Q_INVOKABLE void stopPriority()` dá `RushStopped`, e `Q_INVOKABLE void closeRush()` volta de `RushFinished`/`RushStopped` para `RushIdle`.
- **Que trabalho abre que Python:** `static std::optional<PythonKind> pythonOf(const Job& job)`. Confirme cada caso lendo o `identify()`, o `fillPost()`, o `fetchPost()`, o `fetchIdentified()` e o `fetchFile()`, e cubra com testes.
  - Leitura (`kIdentify`) ou `fill`: rule34 com chave de API não tem Python; o resto é `kGalleryDl`.
  - Download não identificado, com `post` (`fetchPost`): `kGalleryDl`.
  - Download com `engine == kYtDlp`: `kYtDlp`.
  - Download com `kCurl`: sem Python.
- **O `mayTake(job)` no modo:**
  - com Python: monta o `RushSample` com o último `sample_` (memória e pesos) e as contagens dos `pythons_` (`QHash<int, RunningPython>` por run: o `kind` e o `started`, sob o `mutex_`). Só deixa com `mayOpen == kOpen` e `site_limits_.allows(host, abertos nesse host)`;
  - sem Python: abaixo de 6 na etapa e `allows` do host.
  - O host é o `job.page.host()`.
  - Em qualquer espera no modo, a thread usa `wake_.wait(&mutex_, 2000)`.
- **A thread `rush`** (`owl::async::thread<QThread>`, nome `"rush"`, `Busy("rush", kNoLimit)`):
  - a cada `owl::async::sleep_for(1000ms)` lê `memoryNow()` e `processes()`;
  - o peso de cada tipo é o maior `memory_bytes` visto, pelo `name`;
  - grava o `sample_` sob o `mutex_`, chama `wake_.wakeAll()` e manda os números à GUI (`QMetaObject::invokeMethod` em fila) para o `rushChanged`;
  - termina com o modo.
- **A prioridade das threads:** cada thread, antes de cada trabalho, chama `setThisThreadNice(prioritized ? kNormalNice : kBackgroundNice)`. Os Pythons herdam a prioridade de quem os abre.
  - Voltar de 10 para 0 pede o `RLIMIT_NICE` soft ≥ 20. No celular ele é 40 (conferido em 2026-12-27 pelo Termux, um app aberto pelo zygote como o OwlView). No runner do GitHub é 0, e o `setpriority` dá `EACCES`.
  - O `setThisThreadNice` registra no log um erro do `setpriority` uma vez por thread e segue.
- **Uma recusa por excesso no modo:** com `isRefusal(outcome.error)` e o trabalho nem cancelado nem pausado, o `finishRun` não termina o trabalho:
  - o trabalho volta ao começo do `queue_`;
  - a entrada fica `Queued`, com o detalhe "Waiting";
  - chama `site_limits_.refused(host, abertos nesse host + 1)`.
- **O fim:** no `finish()` da GUI, enquanto `Rushing`:
  - cada entrada que acaba soma em `rushDone`, e as que falham também em `rushFailed`;
  - sem nenhuma `Queued`, `Running` nem `Paused`, o estágio vira `RushFinished`;
  - no `RushFinished` e no `RushStopped`: a thread `rush` termina, `site_limits_.clear()`, e o limite volta ao do combo.
- **`rushLeftMs`:** o tempo desde o `prioritize()` dividido por `rushDone`, vezes o que falta. Fica -1 até o primeiro acabar.
- **A notificação:** no modo, o `updateService()` escreve "Downloading everything: %1 of %2".
- **O `onTimeout`:**
  - o `DownloadService.kt` chama um `@JvmStatic external fun timedOut()` do `companion` antes do `stopSelf()`;
  - o `downloadmanager.cpp` registra esse método nativo no construtor (`QJniEnvironment::registerNativeMethods`, como o `ytdlp.cpp` fazia com o `YtDlpLines`);
  - ele chama em fila o `stopPriority()` do manager vivo (um `static QPointer<DownloadManager>`, posto no construtor) e liga o `rushTimedOut`.
- **Nada do modo é guardado.**
- **O log** (`owl::core::applog`, `kJobs`):
  - cada Python aberto no modo: o tipo, o peso usado na conta, a memória livre e o veredito;
  - cada Python que termina no modo: o tipo e o maior peso visto;
  - no construtor, uma linha de aviso quando `lastMemoryLimiterExit()` não é vazio: o Android matou a execução anterior pelo limite de memória, e a regra do modo precisa ser revista.

- [ ] **Step 1: Escrever os testes que falham.** Para testar sem o Android, o `DownloadManager` ganha `void setRushSourceForTest(std::function<owl::core::MemoryNow()>, std::function<std::vector<owl::async::process_info>()>)`.
  - `prioritizeResumesAndRuns`: 2 pausados e 8 na fila, com o `FakeYtDlp` segurando e a fonte de teste dando muita memória e o peso 50 MB para `yt-dlp`. O `prioritize()` faz `rushStage == Rushing`, `rushTotal == 10` e, pelo `QTRY_COMPARE`, 6 `Running`.
  - `rushWaitsForMeasure`: com a fonte devolvendo nenhum processo, só 1 `Running`, e ele continua só por 1 s.
  - `rushStopsOpeningWithoutMemory`: com o `available` abaixo de `threshold + margem + peso`, a contagem de `Running` não passa da que estava, e nenhum é cancelado.
  - `stopPriorityBackToCombo`: no modo com 6 rodando, o `stopPriority()` deixa os 6 terminarem e o próximo lote respeita `maxRunning` (2). `rushStage == RushStopped`.
  - `rushFinishes`: depois do `release()`, `rushStage == RushFinished` e `rushDone == rushTotal`.
  - `refusalRequeues`: um yt-dlp falso que sai com `HTTP Error 429: Too Many Requests` na primeira vez volta para `Queued` sem `Failed`, e o limite daquele host baixa.
  - `pauseDuringRushStaysPaused`: um `pause(row)` no modo deixa a entrada `Paused` até o fim; ela não conta como feita.
  - `rushIsNotKept`: um `DownloadManager` novo, depois de um que estava `Rushing`, começa em `RushIdle`, e os ativos seguem o `maxRunning`.
  - `serviceTimeoutStopsRush`: chamar o handler nativo do timeout (exposto como `static void serviceTimedOutForTest()`) dá `RushStopped` e `rushTimedOut`.
  - `pythonOfJobs`: um caso por regra do `pythonOf`.
  - `rushRaisesThreads`: dá `QSKIP` quando `getrlimit(RLIMIT_NICE)` tem o soft abaixo de 20. Senão, no modo, o yt-dlp falso (que escreve `$(cut -d' ' -f19 /proc/$$/stat)` no log dele) roda com nice 0; fora do modo, com nice 10.
- [ ] **Step 2: Rodar na nuvem e ver falhar.**
- [ ] **Step 3: Implementar.**
- [ ] **Step 4: Rodar na nuvem e ver passar.**
- [ ] **Step 5: Commit**, com o `VERSION`: `Priorizar downloads: o modo no DownloadManager`.

### Task 8: A tela: o botão, a confirmação, a tela do modo e o que o app solta

**Files:**
- Create: `qml/ui/drawers/DownloadRushDialog.qml`
- Modify: `qml/ui/drawers/DownloadsView.qml`, `qml/ui/app/UiMain.qml`, `qml/ui/CMakeLists.txt`, `src/media/thumbs/thumbservice.h/.cpp`, `src/jobs/reducemanager.h/.cpp`, `i18n/qtmediaplayer_pt_BR.ts`
- Test: `tests/tst_ui_downloads.cpp`, `tests/tst_reducemanager.cpp` (crie-o se não houver), e um teste da `ThumbService` para o `held`

**Interfaces:**
- **`ThumbService`:** `Q_INVOKABLE static void setHeld(bool held);`. Nada é feito adiantado enquanto `playing_ || held_` (`held_` sob o `mutex_`).
- **`ReduceManager`:** `Q_PROPERTY(bool held READ held WRITE setHeld NOTIFY heldChanged FINAL)`. Com `held`, nenhuma conversão nova começa, e a que está rodando termina.
- **`DownloadsView`:**
  - um botão com `objectName: "dlPrioritize"` e `text: qsTr("Prioritize downloads")`, no cabeçalho;
  - `visible: root.downloads.active + root.downloads.paused > 0 && !root.downloads.prioritized`;
  - o toque abre um `ConfirmDialog` com:
    - `objectName: "dlPrioritizeConfirm"`;
    - `question: qsTr("The app will be unusable until it finishes.")`;
    - `confirmText: qsTr("OK")` e `danger: false`;
    - `onConfirmed: root.downloads.prioritize()`.
  - O combo `dlMaxRunning` ganha `visible: !root.downloads.prioritized`.
- **`DownloadRushDialog`:** um `AppDialog` no molde do `ThumbCacheDialog.qml`, com `required property DownloadManager downloads`.
  - Abre quando `rushStage` vira `Rushing`. `closePolicy` é `Popup.NoAutoClose` enquanto `prioritized`, e o Voltar não fecha.
  - **Título:**
    - `Rushing`: "Downloading everything";
    - `RushFinished` com `rushFailed == 0`: "All downloaded";
    - `RushFinished` com falhas: "Downloaded, with %n failure(s)";
    - `RushStopped`: "Stopped".
  - **Linhas:**
    - "%1 of %2 · %3 left", com o tempo restante formatado como no `ThumbCacheDialog`;
    - a barra (`objectName: "rushBar"`);
    - "gallery-dl: %1 open" e/ou "yt-dlp: %1 open", só para o tipo com um aberto ou um peso medido;
    - "%1 free · ~%2 per Python", com MB/GB formatados como o app já faz;
    - "You can leave the app: it goes on.".
  - **Botão** (`objectName: "rushButton"`): "Stop" (`downloads.stopPriority()`) enquanto `prioritized`, e "Close" (`downloads.closeRush()`) depois.
- **`UiMain`:** um `Connections` no `downloads.rushChanged`.
  - **Ao entrar em `Rushing`:**
    - `mediaPlayer.stop()`;
    - `ThumbCache.stop()` se `ThumbCache.running`;
    - guarda `TagScan.running` em `rushStoppedScan` e chama `TagScan.stop()`;
    - `reduce.held = true` e `ThumbService.setHeld(true)`;
    - `MemoryCare.freeNow(root.window)`.
  - **Ao sair de `Rushing`:** `reduce.held = false`, `ThumbService.setHeld(false)`, e `TagScan.start()` se `rushStoppedScan`.

- [ ] **Step 1: Escrever os testes que falham.**
  - `prioritizeButtonOnlyWithQueue`: com a lista vazia, `dlPrioritize` não aparece. Com um download segurado pelo `FakeYtDlp`, aparece.
  - `confirmCancelDoesNothing`: tocar em `dlPrioritize` abre o `dlPrioritizeConfirm`, com a pergunta exata. `dlPrioritizeConfirmNo` deixa `rushStage == RushIdle`.
  - `confirmOkCovers`: `dlPrioritizeConfirmYes` dá `Rushing`. O `DownloadRushDialog` aparece, e um Voltar (`Qt::Key_Back`) não o fecha.
  - `stopShowsClose`: um toque em `rushButton` dá `RushStopped`, e o texto vira "Close". Fechar volta a `RushIdle`, e o `dlMaxRunning` reaparece.
  - `finishedShowsAllDownloaded`: depois do `release()`, o título é "All downloaded".
  - `reduceHeldStartsNothing`, no `tst_reducemanager`: com `held`, um `reduce()` fica na fila. Com `held = false`, ele começa.
  - `thumbHeldMakesNothingAhead`: com `ThumbService::setHeld(true)`, nada é feito adiantado.
- [ ] **Step 2: Rodar na nuvem e ver falhar.**
- [ ] **Step 3: Implementar,** com o lupdate.
- [ ] **Step 4: Rodar na nuvem e ver passar.** O `qmllint` fica limpo.
- [ ] **Step 5: Commit**, com o `VERSION`: `Priorizar downloads: o botão, a confirmação e a tela do modo`.

### Task 9: A ponte de debug

**Files:**
- Modify: `src/core/commands/appcommands.h/.cpp`, `src/connection/bridge/protocolapp.cpp`, `qml/ui/app/UiMain.qml`
- Test: `tests/tst_appcommands.cpp`

**Interfaces:**
- **Comando** `prioritizeDownloads`, com o texto de ajuda "downloads the whole queue at once, the app given over to it [stop=1]". Ele emite `prioritizeDownloadsRequested(bool stop)`, no molde do `thumbCache`.
- **No `UiMain`:** `stop` chama `downloads.stopPriority()`; o resto chama `downloads.prioritize()`, sem a confirmação, como o `thumbCache`.
- **No `state` da ponte** (`protocolapp.cpp`, onde o objeto do estado é montado), um objeto `downloads.rush` com:
  - `stage`: `idle`, `rushing`, `finished` ou `stopped`;
  - `galleryDlOpen`, `ytDlpOpen`, `freeMb`, `galleryDlMb`, `ytDlpMb`, `total`, `done` e `failed`.

- [ ] **Step 1: Escrever o teste que falha.** O `tst_appcommands::prioritizeDownloads` faz `app.run("prioritizeDownloads")` e `app.run("prioritizeDownloads stop=1")` e confere o `QSignalSpy` com `false` e depois `true`.
- [ ] **Step 2: Rodar na nuvem e ver falhar.**
- [ ] **Step 3: Implementar.**
- [ ] **Step 4: Rodar na nuvem e ver passar.**
- [ ] **Step 5: Commit**, com o `VERSION`: `Ponte de debug: prioritizeDownloads e o estado do modo`.

### Task 10: Entrega

**Files:**
- Modify: `docs/file-index.md`, `docs/file-index.pt-BR.md` (refeitos), `CLAUDE.md`, `src/CLAUDE.md` (onde o `DownloadManager` e o yt-dlp são descritos: o combo, o modo, o `owl::async::process`, o `YtDlpLines` que saiu), `TODO.md` (o servidor do Image Board Helper em processo, como pendência com o pedido do usuário e a data)

- [ ] **Step 1: Formato e clangd.**
  - Rode o comando de formato da regra de C/C++ do `~/CLAUDE.md`. Esperado: limpo.
  - Rode `native clangd --check=<arquivo> --check-locations=false` em cada `.cpp`/`.h` novo ou mudado, com o banco do build nativo. Esperado: nenhum diagnóstico.
- [ ] **Step 2: Nuvem.** O `Tests` e o `Build APK` ficam verdes no branch.
- [ ] **Step 3: No celular,** com a permissão do usuário para instalar e para mexer no app.
  - Instale com `native maestro B -g -B`.
  - Ponha 20 posts de uma board na fila e toque em "Priorizar downloads". A tela do modo mostra até 6 gallery-dl abertos, a memória livre e o peso medido.
  - O `adb shell dumpsys meminfo` e o log do app mostram cada Python aberto e fechado, com o peso e a memória livre.
  - Toque em "Parar" no meio: volta aos 2 por vez, sem nenhum download perdido.
  - Conferir que o `c2.qti…` do player some do log ao entrar no modo, o item do desenho "como o player solta o decodificador".
- [ ] **Step 4: Commit** da documentação: `Priorizar downloads: a documentação`. Depois, o PR em rascunho, com a permissão do usuário.
