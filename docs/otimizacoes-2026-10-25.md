# Gargalos e otimizações (levantamento de 2026-10-25)

Leitura do código em `main` (`6af931b`) e, para a compilação, o `.ninja_log` e o `compile_commands.json` do `build-max/` e as estatísticas do ccache; o app em si não foi medido no celular: cada item diz onde está, o que custa, quando aparece e o que fazer. Prioridade: **A** (trava a interface ou custa minutos), **B** (custo perceptível em listas grandes), **C** (pequeno, de passagem). Antes de mudar um item A ou B, medir no celular (o log do app, ou um `QElapsedTimer` em volta do trecho).

**Atualizado no fim da tarde:** o estado de cada item, uma segunda medição do build (depois de S1–S4) com tempos isolados por arquivo, PCH e unity build (itens 27–31), constexpr, templates e enums (32–41), threads (42–49) e WebP na Adreno (50–53). Os números continuam de onde estavam; as soluções novas são S8–S11.

**Estado (2026-10-25):**

| Feito | Item | Commit |
|---|---|---|
| ✓ | 3 `mediaKindOf` com cache por extensão | `8d148eb` |
| ✓ | 5 retrato dos fatos fora do mutex, `nth_element` | `4a0175c` |
| ✓ | 11 analisador uma vez só (no `clang-check`) | `eabcc9e` |
| ✓ | 14 / S1 QML gerado em `-O1`, sem ThinLTO | `ffff681` |
| ✓ | 15 / S2 `-gline-tables-only`; 16 / S3 ccache entre caminhos e com PCH | `ee4e0d8` |
| ✓ | 17 / S4 cada moc junto do seu fonte | `5fc09da` |
| ✓ | 42 / S9 nice 10 nas threads de fundo (miniaturas, índice, downloads, redutor com o pipeline, escritas do `StateFile`); o redutor entrou também, ao contrário do S9: o nice só pesa quando há disputa, e assim a conversão cede ao player | `8abd444` |
| ✓ | 44 apagar e Informações fora da thread da interface (`requestInfo`/`infoReady`; a pasta é contada, não listada e ordenada) | `8abd444` |
| ✓ | 45 pools com máximo: `FileActions` 1, `folder_pool_` 2 | `8abd444` |
| ✓ | 49 a lista de codecs do Android aquecida numa thread, 5 s depois da partida | `8abd444` |
| ⏱ | 43 `HomeFeed::rebuild` e 46 leitura do `facts.json`: medidos no log (`homefeed: rebuilt in`, `thumbs: facts.json read in`); mover só se os números pedirem. O 46 tem um risco: uma gravação antes do fim da leitura escreveria os fatos pela metade por cima do arquivo | `8abd444` |
| ✗ | 47 um pool de escrita compartilhado: desnecessário, as threads de um `QThreadPool` ociosas expiram em 30 s, então os 7 pools não seguram 7 threads | — |
| — | 48 threads de decodificação do redutor: precisa medir no celular com um 4K60 de amostra | — |
| ✓ | 40 / S11 `fits` e `bitrate_for` `constexpr`, com `static_assert` (1080p61 recusado na compilação) | `5ca9c10` |
| ✓ | 35 / S10 `enumOr<E>` nos enums lidos de número (downloads, conversões, preferências) | `5ca9c10` |
| ✓ | 41 um relógio só (`clockText`, `TimeText` no QML) e os níveis `constexpr` (`ThumbService::levelFor`, `ThumbLevel` no QML). Três bugs juntos: Informações dava a volta em 24 h; a barra de seek mostrava 1h02m03s como `01:62:03`; um pedido sem tamanho ia para a página de 320, que deixou de existir | `5ca9c10` |
| ✓ | 38 extensões RAW e marcas HEVC em `constexpr std::array` ordenado | `5ca9c10` |
| ✓ | 39 `imageVector` calculado uma vez por imagem | `5ca9c10` |
| ✓ | correção: o timer do `HomeFeed::rebuild` escondia `clock()` (os testes da nuvem pegaram) | `fe96b10` |
| — | 1, 2, 4, 6–10, 12, 18–20, 22–25, 27–34, 36, 37 e 50–53 | pendentes |

## App (C++ e QML)

1. **A — Ordenar a playlist por data, tamanho ou pasta faz um `stat` por entrada na thread da interface.** `src/playlistmodel.cpp:223` (`PlaylistModel::sort`): um `QFileInfo` (`exists`, `size`, `lastModified`) para cada entrada local, no clique do menu. O armazenamento compartilhado do Android é FUSE, onde cada `stat` custa bem mais que num disco local; com centenas ou milhares de entradas o menu congela por um tempo visível. Proposta: tirar os fatos de quem já os tem (`MediaIndex::media()` traz `modified` e `size` de tudo que está nas raízes; `ThumbService` poderia guardar o tamanho e a data junto dos fatos), ou fazer a leitura numa thread e ordenar quando ela voltar.

2. **A — `QImageReader` na thread da interface ao mostrar uma imagem.** `src/playersession.cpp:534` (`showImage`): abre o arquivo e lê o cabeçalho (`size`, `transformation`, `supportsAnimation`) a cada imagem mostrada. Para JPEG e PNG é rápido; para RAW (`qraw`, o LibRaw analisa o arquivo ao abrir), HEIF (`qheif`, ida ao `ImageDecoder` do Android por JNI) e qualquer `content://` (o provedor por JNI), pode levar dezenas a centenas de ms por foto, e o deslizar entre fotos engasga. Proposta: pegar a forma dos fatos do `ThumbService` (já tem `aspect`, e largura e altura de vídeo) e ler o cabeçalho numa thread só quando faltar; ou ler numa thread e mandar a forma depois, como `setShape` já aceita "desconhecida" primeiro.

3. **B — `mediaKindOf()` consulta o `QMimeDatabase` a cada chamada, inclusive com o mutex do `ThumbService` travado.** `src/mediakind.cpp:72`: `mimeTypeForFile(..., MatchExtension)` casa o nome contra centenas de padrões a cada chamada. É chamada para cada arquivo listado no navegador, cada entrada criada na playlist (`entryFor`), cada `want()` (`src/thumbservice.cpp:249`, dentro do `QMutexLocker`, onde as threads de decodificação esperam por ele) e cada `load()`. Proposta: um cache por extensão em minúsculas (`QHash<QString, MediaKind>` com um mutex próprio, ou `thread_local`), o mesmo para `isAnimatedImage` e `isVectorImage`; e, no `want()`, calcular o tipo antes de travar o mutex.

4. **B — Ao adicionar uma pasta, um `want()` e um `facts()` por arquivo, cada um travando o mutex e calculando o SHA-1 da chave.** `src/playlistmodel.cpp:446` (`entryFor`): para 500 arquivos são mil travas do mutex que as threads de miniatura também disputam, mais o `mediaKindOf` de cada um (item 3). Proposta: um `ThumbService::factsFor(QList<QUrl>)` e um único `want(lista)` por bloco adicionado (o `append` de uma lista já é um bloco só).

5. **B — O retrato dos fatos ordena até 20 000 chaves com o mutex travado, na thread da interface.** `src/thumbservice.cpp:527` (`snapshotFacts`, a cada gravação de `facts.json`, até uma por segundo enquanto chegam fatos): `std::sort` completo com duas buscas de hash por comparação, enquanto as threads de decodificação ficam esperando o mutex. Proposta: copiar `used_` e `facts_` com o mutex travado e ordenar depois de soltar; e `std::nth_element` (só separar as `kMaxFacts` mais recentes) em vez do `sort` inteiro.

6. **C — Ordenar o navegador por tipo cria dois `QFileInfo` por comparação.** `src/filebrowser.cpp:694`: `QFileInfo(a.name).suffix()` dentro do comparador, ou seja, O(n log n) alocações. O nó já tem a extensão calculada para o papel `ext`; guardá-la no `Node` ao listar e comparar o campo.

7. **C — Recomendados ordena a pasta de cada vídeo em andamento, de novo a cada um.** `src/homefeed.cpp:262`: até 20 ordenações por natural order de pastas que podem ser as mesmas. Ordenar cada pasta uma vez (um cache local por pasta durante o `refresh`).

8. **C — `HomeFeed::nameFor` procura a fonte em todas as playlists, linearmente.** `src/homefeed.cpp:338` com `PlaylistModel::indexOf` (`src/playlistmodel.cpp:375`): O(entradas) por item de "Continuar assistindo". Pouco hoje (20 itens), mas cresce com as playlists; um índice `QHash<QUrl, int>` no `PlaylistModel`, refeito nas mudanças, serve também a `PlaylistLibrary::locate` e `containsAnywhere`.

9. **C — `Icon.qml` cria um `MultiEffect` em todo ícone, mesmo sem tinta.** `MediaPlayer/Icon.qml:31`: o efeito fica invisível, mas é instanciado (itens e shader) em cada um dos 11 componentes que usam `Icon`, e o colorido custa um passe a mais na GPU quando ligado. Proposta: o `MultiEffect` num `Loader` ativo só quando `tint.a > 0`, ou SVGs já na cor certa (`_Dark.svg`, como o resto dos ícones).

10. **C — A abertura carrega o último vídeo pausado debaixo da tela inicial.** `MediaPlayer/Main.qml:1114` (`session.resume()`): abre a mídia (FFmpeg, MediaCodec, o primeiro quadro) na partida, mesmo que o usuário vá direto para outra coisa. Medir o tempo de partida com e sem; se pesar, carregar só quando o player for mostrado.

## Build e checagens (`buildapk/`)

11. **A — Cada fonte é analisado três vezes nas checagens, e o analisador estático roda duas.** `buildapk/checks.py` (`Sources.jobs`): `clangd --check`, `clang-tidy` e `clang-check --analyze` por arquivo, cada um recompilando o arquivo inteiro. O `.clang-tidy` já liga `clang-analyzer-*` (linha 20), ou seja, o `clang-tidy` já roda o mesmo analisador que o `clang-check --analyze` roda de novo. A primeira rodada completa levou 3105 s para 205 tarefas. Tirar o `clang-check` cortaria perto de um terço. A diferença: o `clang-tidy` respeita `NOLINT`, o `clang-check` não (foi por isso que o achado do `thumbservice.cpp:182` apareceu, e acabou corrigido no código). Decisão do usuário, porque a regra dele é "todas".

12. **B — `clangd --check` também em cada header, à parte.** `buildapk/checks.py` (`Sources.jobs`, o laço dos `headers`): cada header vira uma tradução inteira de novo, com as flags inferidas de um `.cpp`. Isso pega o que só aparece no header sozinho (um include faltando), ao custo de um parse completo por header. O cache já evita repetir os headers que não mudaram; ir além exigiria agrupar headers numa só tradução, o que o `clangd --check` não oferece. Manter, mas é a segunda maior parte do tempo das checagens.

13. **C — O Gradle já está ajustado à memória do celular.** O passo `java` do log mostra o que vale: `-Xmx1536m`, `org.gradle.workers.max=2` e o compilador Kotlin `in-process`, todos do `~/.gradle/gradle.properties` do Termux, que ganha do template do Qt (`-Xmx3200m`). Nada a mudar; registrado para não "corrigir" o template à toa.

## Compilação (medido no `.ninja_log` do `build-max/`, build completo de hoje)

O `.ninja_log` dá o tempo de cada alvo: 701 alvos, **3479 s de trabalho somado** (tempo de parede, com 3 jobs e o celular esquentando: serve para comparar, não é CPU pura). Por grupo:

| Grupo | Tempo | Alvos |
|---|---|---|
| C++ gerado do QML (qmlcachegen AOT, `MEDIAPLAYER_QML_AOT` nos presets `-max`) | 1685 s (48%) | 65 |
| Fontes do app (`src/`) | 573 s | 52 |
| moc (`mocs_compilation.cpp`, uma unidade só) | 180 s no grupo, 44,6 s nesse arquivo | 60 |
| Link do `libMediaPlayerApp` (ThinLTO) | 114 s, serial | 1 |
| Gradle (`MediaPlayerApp.apk`) | 106 s, serial | 1 |

Os mais lentos: `Main.qml` gerado 50 s, `mocs_compilation.cpp` 44,6 s, `FileBrowserPanel.qml` e `DownloadsView.qml` 35 s cada, a PCH 32 s, `qmltyperegistrations.cpp` 31,7 s.

14. **A — O C++ gerado do QML é metade do build `-max`, e compila com `-O3`, ThinLTO e `-g`.** Cada `.qml` vira um `.cpp` de 20 a 50 s. Esse código é quase todo chamada ao runtime do QML (`QV4`); `-O3` e LTO rendem pouco nele e custam muito. **Solução:** nos três módulos, com `MEDIAPLAYER_QML_AOT`, compilar o alvo do módulo em `-O1` e sem LTO (a compilação para C++ continua, só a otimização dele cai). Ver "Soluções prontas", S1. Conferir depois com o profiler de QML que o tempo das bindings não piorou.

15. **A — `-g` em todo build, vindo do toolchain do NDK.** `android.toolchain.cmake` põe `-g` em `CMAKE_CXX_FLAGS`; os presets são `Release` mas não o tiram. Com ThinLTO, a informação de depuração vai no bitcode até o link (os 114 s), aumenta a memória do `ld.lld` e o tempo do `strip` do Gradle; o APK sai sem ela de qualquer jeito. **Solução:** `-gline-tables-only` nos presets (mantém arquivo e linha para o `ndk-stack` simbolizar um crash, a uma fração do custo), S2. Medir: tempo do link e do passo `apk`, e o tamanho do `build-max/`.

16. **A — O ccache acerta 28,5% (725 de 2540).** Duas causas: `base_dir` vazio e `hash_dir = true` (o mesmo fonte na `main`, no worktree ou pelo link `~/fedora` do Termux tem outro caminho absoluto, e nunca acerta o do outro), e as compilações com PCH sem `-Xclang -fno-pch-timestamp`, que a documentação do ccache pede com clang. **Solução:** S3 (`ccache.conf` do Termux e uma flag nos presets). Medir: `ccache -z`, um build com só um `.cpp` tocado num worktree novo, `ccache -s`.

17. **B — O moc inteiro numa unidade só (`mocs_compilation.cpp`, 44,6 s, serial).** Nenhum `.cpp` inclui o próprio `moc_*.cpp`, então o AUTOMOC junta os 30 headers com `Q_OBJECT`/`Q_GADGET` num arquivo, compilado em `-O3` com LTO por um job só. **Solução:** `#include "moc_<nome>.cpp"` no fim de cada `.cpp` cujo header tem `Q_OBJECT` (S4): o AUTOMOC detecta e tira esse moc do arquivo único, e cada um compila junto com o seu `.cpp`, em paralelo e com a PCH. É o que a documentação do Qt recomenda para builds grandes.

18. **B — O link com ThinLTO usa 3 threads (`--thinlto-jobs=3`) quando nada mais roda.** O link é o fim serial do build (114 s); o SM6115 tem 4 núcleos grandes. **Solução:** escolher os jobs do ThinLTO pela memória livre, como o `build_jobs()` faz para a compilação (3 ou 4), passando `-DCMAKE_SHARED_LINKER_FLAGS_RELEASE` no configure; ou simplesmente 4 se a memória do link não for o limite (medir o pico com `/proc/<pid>/status` do `ld.lld`).

19. **B — Gradle 106 s num build incremental.** Provável que seja o empacotamento: ~100 MB de `.so` (Qt, FFmpeg, o app) comprimidos a cada build por causa do `legacyPackaging` (necessário: o `libpython.so` do yt-dlp roda como processo, de dentro da pasta nativa), mais o `strip` de cada `.so`. **Solução:** medir primeiro (`./buildApk.py -xv` dá o Gradle em nível info, com o tempo de cada tarefa); se o `strip` pesar, o S2 (menos informação de depuração) já o encurta; se a compressão pesar, nada a fazer sem tirar o `legacyPackaging`.

20. **C — As checagens começam só depois do Gradle.** O passo `lint` espera o `apk`, mas só precisa do `compile_commands.json` e da PCH, que existem desde o meio do build. **Solução:** rodar as checagens de C++ enquanto o Gradle empacota (os dois são seriais no fim). Cuidado com a memória: o daemon do Gradle tem 1,5 GB e três `clangd` passam de 1 GB; só com `MemAvailable` acima de ~3 GB, ou com 1 job de checagem nesse intervalo.

21. **C — `-O3` aparece duas vezes na linha de compilação** (o `CMAKE_CXX_FLAGS_RELEASE` do preset e o padrão do toolchain). Inofensivo; registrado para não estranhar.

## Compilação, segunda medição: PCH e unity (depois de S1–S4)

O build completo de `build-max/` das 13:06 às 13:36 (694 alvos, 1805 s de parede, quase sempre 3 jobs) soma 5342 s no `.ninja_log`, mais que os 3479 s da primeira medição, apesar de S1–S4. **A soma não serve para comparar builds:** o `qraw_init.cpp`, que tem duas linhas, levou 66 s nesse build, 26 s num anterior e **16 s sozinho**. Calor, memória (o zram tinha 1,6 GB em uso) e os outros jobs pesam mais que as flags. Por isso as medições abaixo são de um compile por vez, com o celular ocioso (`native`, a linha do `compile_commands.json` sem o ccache):

| Unidade | Sozinho | O que pesa |
|---|---|---|
| `qraw_init.cpp` (2 linhas: `#include <QtPlugin>` e `Q_IMPORT_PLUGIN`) | 16,0 s | pré-processar 1,3 s (141 567 linhas, 1537 headers); `-fsyntax-only` 12,4 s; `-O0` sem LTO 14,3 s |
| `src/naturalorder.cpp` (com a PCH do app) | 1,5 s | — |
| `MediaPlayer_TileView_qml.cpp` (C++ do qmlcachegen, 81 KB, `-O1`) | 20,6 s | **só os seus headers: 16,2 s** (`-fsyntax-only` de um arquivo com os mesmos `#include`) |

No `build/` do dia a dia (QML só em bytecode), cada `.cpp` do qmlcachegen tem 12 KB e só inclui `<QtQml/qqmlprivate.h>` e `<QtCore/qhash.h>`, e mesmo assim leva 21,4 s (mediana de 27 arquivos, 571 s no total). Os `*_init.cpp` e `*plugin*.cpp` levam 19,5 s (mediana de 12) e as typeregistrations dos módulos 17,8 s.

**O parse dos headers do Qt custa de 12 a 16 s por unidade de tradução neste celular, e 129 das 169 unidades do `build-max/` (105 de 135 no `build/`) compilam sem PCH:** 65 do qmlcachegen, 20 de init e plugin, 17 do rcc (leves: 0,9 s de mediana, sem headers do Qt), 11 do `vreduce_core`, 9 mocs de outros alvos, os 4 leitores de imagem e 3 typeregistrations. O link caiu para 48 s (eram 114–140 s), provavelmente pelo S2.

27. **A — PCH nos três módulos QML (`Config`, `MediaControls`, `MediaPlayer`).** Cada `.qml` vira um `.cpp` que gasta ~16 dos seus ~20 s nos headers do QML. Com uma PCH, cada um cai para o seu próprio código mais o carregamento da PCH: perto de 4–5 s no AOT e de 1–2 s no bytecode. Ganha-se **em cada edição de um `.qml`** (recompila o `.cpp` dele: ~20 s → ~5 s) e no build limpo (65 × ~15 s ≈ 16 min de CPU no `build-max/`, ~5 min de parede com 3 jobs). As typeregistrations dos módulos (3 × ~21 s) vêm junto. O Qt não impede: os `.cpp` do qmlcachegen não têm `SKIP_PRECOMPILE_HEADERS` nem `SKIP_UNITY_BUILD_INCLUSION` (`Qt6QmlMacros.cmake`; só a saída do rcc, o init dos recursos, o qmltc e o moc são marcados). **Solução:** S8. Medir: `touch MediaPlayer/TileView.qml` e o tempo do `.o` dele no `.ninja_log`, antes e depois.

28. **C — Os 20 `*_init.cpp`/`*plugin*.cpp`: ~16–20 s cada para duas linhas.** O Qt os marca `SKIP_PRECOMPILE_HEADERS` (`Qt6CoreMacros.cmake:2711`) e cada um é um alvo próprio, então PCH não se aplica. Só pesam no build limpo ou quando as flags mudam (depois o ccache acerta): uns 6 min de CPU. Investigar antes de mexer: os três módulos QML são estáticos e entram direto no app; com `NO_PLUGIN` e o alvo de apoio linkado, os `*plugin*.cpp` deles sumiriam, mas o registro dos tipos teria de ser garantido de outro jeito (a documentação do `qt_add_qml_module`).

29. **C — Unity build: não no `src/`, nem nos módulos QML; sim no `vreduce_core`.**
    - **`src/`:** 12 nomes se repetem nos namespaces anônimos (conferido por script, só as definições no nível do namespace): `context` em seis arquivos; `keyOf` em quatro; e em dois cada `kWidth` e `kHeight` (`seekpreview.cpp`, `scenepreview.cpp`), `kindName`, `processId`, `progressText`, `kService`, `clock`, `translate`, `uriOf` e `resolver`. Além disso, cada edição recompilaria o lote inteiro. Com a PCH, o header já custa ~1 s por arquivo, então sobra pouco a ganhar.
    - **Módulos QML:** depois do item 27, o custo é o código de cada arquivo. No AOT, um lote de arquivos gerados de 80 a 600 KB num só `clang` arrisca o lmkd, e uma edição de `.qml` recompilaria o lote.
    - **`vreduce_core`:** 11 arquivos, só Android, quase nunca editados e sem PCH. Só um nome colide: `max_fps`, em `probe.cpp` e `pipeline.cpp`. Renomeado esse, `set_target_properties(vreduce_core PROPERTIES UNITY_BUILD ON UNITY_BUILD_BATCH_SIZE 4)`. Ganho de 1 a 2 min de CPU por build limpo.

30. **C — O `format` roda antes de todo build, em série: 4,4 s.** `MEDIAPLAYER_AUTO_FORMAT` põe o alvo `format` como dependência de cada alvo C++, e o `cmake/format.py` passa o `clang-format` em todos os arquivos, um de cada vez, toda vez. **Solução:** um carimbo (`<build>/format.stamp` com o mtime de cada arquivo) para formatar só os que mudaram desde a última vez, ou 3 processos em paralelo. Ganha ~4 s em cada build incremental, justo o caso mais comum.

31. **B — Medir antes de subir os jobs: o build parece limitado por memória, não por CPU.** Com 3 jobs, um arquivo trivial levou 4× o seu tempo sozinho. Um `.cpp` do QML no AOT passa de 1 GB no `clang`, e havia 1,6 GB no zram. Medir o pico de cada compile (`/proc/<pid>/status`, `VmHWM`) e o tempo de parede com `-j2` contra `-j3` nos presets `-max`. Se `-j2` empatar, é o swap que manda, e o `build_jobs()` deveria olhar o tamanho do arquivo além da memória livre.

## Soluções prontas (código e configuração)

**S1 — QML gerado em `-O1` e sem LTO** (item 14). Em `MediaPlayer/CMakeLists.txt`, `MediaControls/CMakeLists.txt` e `Config/CMakeLists.txt`, depois do `qt_add_qml_module(<Módulo> …)`:

```cmake
if(MEDIAPLAYER_QML_AOT)
    # The generated C++ is mostly calls into Qt's QML runtime: -O3 and LTO
    # bought little there and were half of the -max build (2026-10-25).
    set_target_properties(MediaPlayer PROPERTIES INTERPROCEDURAL_OPTIMIZATION OFF)
    target_compile_options(MediaPlayer PRIVATE -O1)
endif()
```

(`MediaPlayer` → o nome do alvo de cada módulo; o último `-O` da linha vence o `-O3` do preset.)

**S2 — menos informação de depuração** (item 15). Em `CMakePresets.json`, no `android` e no `termux` (os `-max` herdam):

```json
"CMAKE_C_FLAGS_RELEASE": "-O3 -DNDEBUG -gline-tables-only",
"CMAKE_CXX_FLAGS_RELEASE": "-O3 -DNDEBUG -gline-tables-only"
```

(`-O3 -DNDEBUG` é o que o CMake já usa para Release com clang: só o `-gline-tables-only` é novo) e nos `-max`, `"-O3 -DNDEBUG -mtune=cortex-a73 -gline-tables-only"`. O `-gline-tables-only` vem depois do `-g` do NDK e o substitui. Um configure novo é preciso (`buildApk.py` reconfigura quando o `CMakePresets.json` muda).

**S3 — ccache entre caminhos e com PCH** (item 16). No `~/.config/ccache/ccache.conf` do Termux:

```ini
base_dir = /data/data/com.termux/files/usr/var/lib/proot-distro/containers/fedora/rootfs/root
hash_dir = false
```

e no `CMakeLists.txt`, junto do `target_precompile_headers(MediaPlayerApp …)`, `target_compile_options(MediaPlayerApp PRIVATE -Xclang -fno-pch-timestamp)` (a documentação do ccache: com clang, sem essa flag a PCH não é cacheável de forma confiável; no alvo, não em `CMAKE_CXX_FLAGS` do preset, que poderia substituir as flags que o toolchain do NDK põe). O `base_dir` também cobre o link `~/fedora` se ele for resolvido antes (o ccache usa o caminho real), e o `hash_dir = false` aceita que a informação de depuração aponte para o diretório do build que gerou o objeto primeiro.

**S4 — o moc junto de cada fonte** (item 17). No fim de cada `src/<nome>.cpp` cujo `src/<nome>.h` tem `Q_OBJECT`:

```cpp
#include "moc_<nome>.cpp"
```

Os headers sem `.cpp` (`inforows.h` e outros só com `Q_GADGET`) continuam no `mocs_compilation.cpp`, que encolhe para eles. Um script pode fazer todos: para cada `.h` com `Q_OBJECT` e um `.cpp` de mesmo nome, acrescentar a linha se ainda não estiver lá.

**S5 — `mediaKindOf` com cache por extensão** (item 3 do app):

```cpp
MediaKind mediaKindOf(const QString& file_name) {
  const QString ext = QFileInfo(file_name).suffix().toLower();
  static QMutex mutex;
  static QHash<QString, MediaKind> known;
  {
    const QMutexLocker lock(&mutex);
    if (const auto it = known.constFind(ext); it != known.cend()) return *it;
  }
  // ...the current lookup, by the MIME database...
  const QMutexLocker lock(&mutex);
  known.insert(ext, kind);
  return kind;
}
```

Atenção: hoje o casamento é pelo nome inteiro (`mimeTypeForFile(name, MatchExtension)`), que reconhece extensões compostas (`.tar.gz`, não relevantes aqui); confirmar com o `tests/tst_mediakind.cpp` que nada muda.

**S6 — a ordenação da playlist sem `stat` na thread da interface** (item 1 do app). Em `PlaylistModel::sort`, para `ByDate`/`BySize`, tirar `size` e `modified` do `MediaIndex::instance()->media()` (um `QHash` por fonte, montado uma vez por ordenação) e só fazer `QFileInfo` para quem não estiver lá (fora das raízes indexadas); ou levar a coleta dos fatos para o `folder_pool_` e aplicar a ordem quando voltar, mantendo a entrada atual.

**S7 — o retrato dos fatos sem segurar o mutex** (item 5 do app). Em `ThumbService::snapshotFacts`, com o mutex só copiar `used_`, `facts_` e `remote_` (cópias rasas do Qt, com contagem de referência: baratas); soltar; então escolher as `kMaxFacts` mais recentes com `std::nth_element` em vez de `std::sort`, e montar o `SavedFacts`.

**S8 — PCH nos módulos QML** (item 27). No `CMakeLists.txt` da raiz, depois do bloco `MEDIAPLAYER_QML_AOT` (os alvos já existem ali; o `target_compile_options(Config …)` de hoje já é chamado da raiz):

```cmake
# Each QML file's C++ from qmlcachegen (bytecode-only too) parses Qt's QML
# headers first: about 16 of each file's 20 s on the phone (2026-10-25).
foreach(module Config MediaControls MediaPlayer)
    target_precompile_headers(${module} PRIVATE
        <QtQml/qqmlprivate.h> <QtQml/qqmlengine.h> <QtQml/qqmlcomponent.h>
        <QtQml/qqmlcontext.h> <QtQml/qjsvalue.h> <QtQml/qjsprimitivevalue.h>
        <QtQml/qqmllist.h> <QtCore/qdatetime.h> <QtCore/qtimezone.h>
        <QtCore/qrandom.h> <QtCore/qurl.h> <QtCore/qvariant.h>
        <cmath> <limits> <type_traits>)
    if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
        target_compile_options(${module} PRIVATE
            "SHELL:-Xclang -fno-pch-timestamp")
    endif()
endforeach()
```

A lista é a dos `#include` que o qmlcachegen escreve no topo de cada arquivo AOT. Cada módulo compila a sua PCH, com as suas flags (`-O1` no AOT). Dá para tentar `target_precompile_headers(Config REUSE_FROM MediaPlayer)`, mas isso só funciona se as definições e flags forem iguais; se o clang reclamar da PCH, fica uma por módulo.

**S9 — threads de fundo com prioridade de verdade** (item 42). Num header pequeno (`src/threadpriority.h`):

```cpp
#include <sys/resource.h>

// QThread::LowPriority does nothing on Linux (SCHED_OTHER has a single
// static priority). nice does, and there it applies to the calling thread:
// Android's THREAD_PRIORITY_BACKGROUND is this same 10.
inline void lowerThisThread() { setpriority(PRIO_PROCESS, 0, 10); }
```

Chamado na primeira linha do `run()` do `ThumbService`, do `MediaIndex` e do `DownloadManager`, e no primeiro job de cada pool dedicado (as threads de um `QThreadPool` são reaproveitadas, e o nice fica nelas). O pipeline do redutor fica de fora: ele quer vazão.

**S10 — enum vindo de número, conferido** (item 35):

```cpp
#include <QMetaEnum>

// value as the Q_ENUM E when it is one of E's keys, else fallback: a saved
// number from another version, or a damaged file.
template <typename E>
E enumOr(int value, E fallback) {
  return QMetaEnum::fromType<E>().valueToKey(value) != nullptr
             ? static_cast<E>(value)
             : fallback;
}
```

Usos: `downloadmanager.cpp:130` (`Quality` do QSettings, hoje sem conferir), `:565–566` e `reducemanager.cpp:710–711` (`Status`/`Destination`/`Quality` do JSON, sem conferir), `preferences.cpp:33–39` (a conferência feita à mão). O teste: `enumOr<DownloadManager::Quality>(99, DownloadManager::Up1080) == Up1080`.

**S11 — a regra do decodificador em tempo de compilação** (item 40). Em `src/reduce/probe.hpp`, no lugar da declaração:

```cpp
constexpr bool fits(int w, int h, double fps) {
  constexpr int kLong = 1920, kShort = 1088;  // The decoder's size limit.
  const bool size_ok =
      (w <= kLong && h <= kShort) || (w <= kShort && h <= kLong);
  const std::int64_t macroblocks =
      std::int64_t{(w + 15) / 16} * ((h + 15) / 16);
  // Rounded by hand: libc++'s std::round isn't constexpr yet.
  const auto rate = static_cast<std::int64_t>(fps + 0.5);
  return size_ok && macroblocks * rate <= 489'600;
}
static_assert(fits(1920, 1080, 60.03));  // Phones' 1080p60.
static_assert(fits(1080, 1920, 30));     // Tall.
static_assert(!fits(1920, 1080, 120));
static_assert(!fits(2560, 1440, 30));
```

O mesmo vale para `even()` e `bitrate_for()`; `plan_output()` depende de `std::lround`, que pode ficar como está.

## Pesquisa: OpenGL ES em C++ para as miniaturas, a prévia do vídeo e texturas comprimidas

Pedido do usuário em 2026-10-25: desenhar as miniaturas com OpenGL ES em C++, tocar a prévia do vídeo por ele, comprimir as miniaturas em BC1, e o caminho de volta (textura para imagem). Fontes: as extensões da própria GPU (`adb shell dumpsys SurfaceFlinger`), a documentação do Qt 6.12 (`Image`, `QNativeInterface::QSGOpenGLTexture`, `QRhi`) e os ports do vcpkg do Termux.

**A GPU do celular:** `Qualcomm Adreno (TM) 610, OpenGL ES 3.2 V@0615.102.A`. Formatos comprimidos: `GL_KHR_texture_compression_astc_ldr` (ASTC), `GL_OES_compressed_ETC1_RGB8_texture` (ETC1), e ETC2/EAC, obrigatórios no OpenGL ES 3.0 (por isso fora da lista de extensões). Para vídeo: `GL_OES_EGL_image`, `GL_OES_EGL_image_external(_essl3)` e `EGL_ANDROID_image_native_buffer` (o quadro do MediaCodec direto numa textura, sem cópia). **Não há `GL_EXT_texture_compression_s3tc`: BC1 (DXT1) não existe nessa GPU.** Uma textura BC1 teria de ser descomprimida pela CPU antes de ir para a GPU, o oposto do que se quer. A documentação do `Image` do Qt diz o mesmo: BCn para desktop, "ETC2 or ASTC" para celular.

### O formato: ETC2 ou ASTC no lugar do BC1

Uma página de 640 × 360 (a maior das três) ocupa, na GPU:

| Formato | Bits por pixel | Bytes | Contra RGBA8 |
|---|---|---|---|
| RGBA8 (hoje: o WebP é decodificado para isso) | 32 | 921 600 | 1× |
| ETC2 RGB8 (como o BC1, sem alfa) | 4 | 115 200 | 8× menor |
| ASTC 6×6 | 3,56 | ~102 400 | 9× menor |
| ASTC 8×8 | 2 | 57 600 | 16× menor |

Com 30 miniaturas na tela são ~27 MB de textura hoje contra ~3,5 MB em ETC2. A qualidade do ETC2 é parecida com a do BC1; o ASTC 6×6 é melhor por bit. As miniaturas não têm alfa, então os formatos RGB bastam.

**No disco**, o WebP (q72, ~30–50 KB por página de 640) continua menor que um ETC2 cru (115 KB). Saídas: (a) guardar as duas formas, o WebP como original e um `.ktx` ETC2 por nível que aparece na tela, refeito do WebP quando faltar; ou (b) um arquivo só em **KTX2 com Basis Universal** (ETC1S, ~1–2 bits por pixel, supercomprimido), convertido para ETC2 ou ASTC na hora de carregar, numa thread (a conversão é rápida, uma tabela por bloco, sem recomprimir). O vcpkg do Termux tem os dois: `ktx` 4.4.2 (a `libktx` da Khronos: o contêiner KTX2, `ktxTexture2_CompressAstc`, `ktxTexture2_CompressBasis` e `ktxTexture2_TranscodeBasis`, com zstd) e `basisu` 2.50. Não há `astc-encoder` nem `etcpak` separados nele; a `libktx` já traz o codificador ASTC.

### Como a textura chega na cena do Qt Quick (API pública)

1. **O mais simples:** o `Image` do QML carrega `KTX`, `PKM` e `ASTC` direto de um arquivo (`source: "file:///…/<sha1>-640.ktx"`; o formato dentro tem de ser um que a GPU aceite, senão o `Image` não mostra nada). Perde-se o `ThumbProvider` (a fila com prioridade e o cancelamento quando a miniatura sai da tela), a menos que o provedor só decida *qual* arquivo mostrar. A página lista KTX (a versão 1); KTX2 não aparece na documentação do 6.12, então o KTX2 seria lido pela `libktx` e entregue por uma fábrica (2).
2. **Mantendo o `ThumbProvider`:** a `QQuickImageResponse` devolve uma `QQuickTextureFactory` (pública) cujo `createTexture(QQuickWindow*)` roda na thread de renderização: lá, `glGenTextures` + `glCompressedTexImage2D(GL_TEXTURE_2D, 0, GL_COMPRESSED_RGB8_ETC2, …)` e `QNativeInterface::QSGOpenGLTexture::fromNative(id, window, size)`. A documentação diz que `fromNative` é "suitable for 2D RGBA textures only": uma textura comprimida ainda é `GL_TEXTURE_2D` amostrada do mesmo jeito, mas é fora do documentado, então testar. Só com OpenGL ES (o app já força GLES por causa do MediaCodec; ver "Vulkan" em Known issues).
3. **`QRhi`** (`rhi/qrhi.h`, com `QRhiTexture::ETC2_RGB8` e `ASTC_*`): é a forma limpa e independente de API, mas exige `Qt6::GuiPrivate` (API "semi-pública", sem garantia entre versões), o que o projeto evitou até aqui (o nome da GPU no `MediaInfo` ficou de fora por isso).

### Gerar a miniatura pela GPU (decodificar e reduzir)

Hoje: `MediaMetadataRetriever.getScaledFrameAtTime` (decodifica no hardware, mas a conversão de cor, a cópia do `Bitmap` e a redução são na CPU) e o WebP pela `libwebp`.

Pela GPU, em C++ com o NDK (o app já linka `mediandk` para o redutor): `AMediaExtractor` até o quadro-chave perto de 30% → `AMediaCodec` com a saída num `AImageReader` (`AIMAGE_FORMAT_PRIVATE`, uso `GPU_SAMPLED_IMAGE`) → `AHardwareBuffer` → `eglCreateImageKHR(EGL_NATIVE_BUFFER_ANDROID)` → `glEGLImageTargetTexture2DOES` numa textura `GL_TEXTURE_EXTERNAL_OES` → desenhar num FBO do tamanho da página (a GPU faz a conversão YUV→RGB e a redução de uma vez) → ler de volta (abaixo) → WebP e/ou ETC2. Num contexto EGL próprio, fora do da janela, numa thread de trabalho (um `EGL_PBUFFER` de 1×1 basta, o FBO é o alvo). Ganho esperado em vídeos grandes (4K: a CPU não converte nem reduz 8 milhões de pixels por quadro); custo: o código do seek que o retriever já faz (o quadro-chave, a rotação), e um decodificador de hardware ocupado enquanto isso (o `ThumbService` já empresta o decodificador às prévias). O `TODO.md` ("Miniaturas pela GPU") já pede medir antes: o retriever contra este caminho, num 1080p e num 4K.

Sem código de GL próprio: um `MediaPlayer` escondido com um `QVideoSink`, e `QVideoFrame::toImage()`, que nos quadros do MediaCodec converte na GPU pelo RHI do Qt e lê de volta. Mais simples, mas um player inteiro (FFmpeg, áudio desligado) por miniatura.

### A prévia do vídeo

Já está no melhor caminho: o modo Play da prévia (`SceneThumbnail.qml`) usa um `MediaPlayer` mudo e um `VideoOutput`, e o Qt Multimedia desenha o quadro do MediaCodec da textura `ExternalOES`, sem passar pela CPU. Um player próprio em GLES só traria vantagem para efeitos (várias prévias numa textura só, um mosaico), e o limite real é outro: o número de sessões do decodificador de hardware ao mesmo tempo, que a regra "só com o vídeo principal parado" já respeita. Para importar um quadro externo numa cena própria, `QSGOpenGLTexture::fromNativeExternalOES` (Qt 6.1+) existe na API pública.

### De volta: da textura para a imagem

- **`glReadPixels` síncrono** para a pipeline até a GPU terminar: só serve no tamanho já reduzido (640 × 360 × 4 = 0,9 MB), nunca no quadro inteiro.
- **Assíncrono (GLES 3.0):** `glReadPixels` para um PBO (`GL_PIXEL_PACK_BUFFER`) + `glFenceSync`; no quadro seguinte (ou após `glClientWaitSync`), `glMapBufferRange` e copiar. Não trava a thread que desenha. É o certo para o caminho "Gerar pela GPU" acima.
- **Pelo Qt:** `QQuickItem::grabToImage(targetSize)` (público, assíncrono) renderiza um item da cena, por exemplo o `VideoOutput` de uma prévia, numa imagem do tamanho pedido; serve para tirar uma miniatura do quadro que já está na tela, sem código de GL. `QRhi::readBackTexture` faz o mesmo para uma textura, mas é a API semi-pública.
- **De uma textura comprimida de volta para RGBA** (para gravar um WebP ou mostrar onde a GPU não tem o formato): a `libktx`/`basisu` descomprimem na CPU; ou desenhar a textura num FBO RGBA e ler como acima.

### Recomendação, em ordem

1. Esquecer o BC1 neste celular; o alvo é **ETC2 RGB8** (universal no OpenGL ES 3.0) ou **ASTC 6×6** (melhor qualidade, a Adreno 610 tem).
2. Medir primeiro o que pesa de verdade: a memória de textura das listas (o `MemoryCare` já loga o residente) e o tempo de gerar uma miniatura (retriever) num 1080p e num 4K.
3. Se a memória das listas pesar: o WebP fica como original e um `.ktx` ETC2 por nível na tela, entregue pela fábrica de textura do `ThumbProvider` (2 acima), com `libktx` do vcpkg; os testes de host conferem que o arquivo decodifica igual.
4. Se gerar pesar (vídeos 4K): o caminho NDK → `AHardwareBuffer` → EGLImage → FBO → PBO, numa thread com contexto EGL próprio.
5. A prévia fica como está.

## As miniaturas em WebP (o formato atual)

**Hoje:** cada miniatura é WebP com perda, qualidade 72, sem alfa (`WebPEncodeRGB`, `src/thumbservice.cpp:114`), em três arquivos pelo lado maior (640, 256 e 128: um por vista da gaveta), `thumbs/v4/<sha1 da fonte>-<lado>.webp` no cache do app (que o "Limpar cache" do Android esvazia). Lidas por duas threads (`readers_`) com `WebPDecodeRGBAInto` para um `QImage::Format_RGBA8888` (`src/imagefetch.cpp:93`); uma página menor que falte é reduzida da de 640 com `Qt::SmoothTransformation` e gravada. Os tamanhos reais não deu para medir: o cache é privado do app e o build de release não é depurável (`run-as` recusa); pela qualidade 72, uma página de 640 × 360 deve ficar na casa de dezenas de KB.

WebP é a escolha certa para o disco aqui: bem menor que JPEG na mesma qualidade, decodificação rápida em NEON, e o `libwebp` já está no app (vcpkg). AVIF comprimiria mais, mas codificar AVIF é muito mais lento; ETC2/ASTC são para a GPU, não para o disco (ver a seção anterior). O que dá para melhorar no uso dele:

22. **B — Decodificar para `RGBX8888`, não `RGBA8888`.** As miniaturas não têm alfa (o `WebPDecodeRGBAInto` escreve 255 no alfa), mas `Format_RGBA8888` diz ao Qt que há alfa não pré-multiplicado; ao enviar a textura, o scene graph converte esse formato (para pré-multiplicado) numa passada a mais por miniatura, na thread de renderização. `QImage::Format_RGBX8888` tem a mesma disposição na memória (R, G, B, 255) e é opaco: o mesmo `WebPDecodeRGBAInto` serve, só muda o formato do `QImage`. Conferir no `qsgplaintexture.cpp` do Qt 6.12 quais formatos sobem sem conversão antes de medir o ganho.

23. **B — A codificação pela API avançada, para escolher a velocidade.** A API simples (`WebPEncodeRGB`) usa `method` 4 (de 0, mais rápido, a 6, menor arquivo) e não deixa mudar. Com `WebPConfig` (`WebPConfigPreset(&config, WEBP_PRESET_PHOTO, 72)`, `config.method = 2` ou 3, `config.thread_level = 1`) e `WebPPicture`, a codificação de cada página fica mais rápida com diferença pequena de tamanho; é a etapa que roda na thread de decodificação, que as prévias também esperam (`borrowDecoder`). Medir: tempo e tamanho por página com `method` 2, 3 e 4 numa amostra de vídeos.

24. **C — As três páginas de cada fonte vêm de uma redução por vez.** `fitted(top, level)` reduz a de 640 para 256 e depois a de 640 de novo para 128. Reduzir a de 256 para a de 128 lê cerca de 6× menos pixels (2,5× menos por lado), com resultado visual igual nesse tamanho. Uma linha: `fitted(page256, 128)`.

25. **C — Decodificação já no tamanho pedido, quando faltar o arquivo menor.** Hoje uma página de 256 ou 128 que falta é decodificada a 640 e reduzida pelo Qt. O `libwebp` decodifica direto num tamanho menor (`WebPDecoderConfig`, `options.use_scaling = 1`, `scaled_width`/`scaled_height`), sem a imagem de 640 inteira na memória. Os três arquivos continuam valendo para a rolagem (decodificar um arquivo de 128 é mais barato que reduzir um de 640); isto é só para o caso da falta.

26. **C — Nada de `fsync`, nem precisa.** As páginas são gravadas ao lado e renomeadas, sem `fsync` (`writePage`), o que está certo para um cache: uma página perdida num desligamento é refeita. Registrado para não "consertar".

## constexpr, templates e enums

O código já usa bem `constexpr` nas constantes (87 delas em `src/`) e `if constexpr` no `Preferences::store`. O que falta é trocar texto por tipo onde o código compara strings que são, na prática, enums, e juntar o que está repetido. O ganho é mais tipagem (a regra do QML fortemente tipado, e o compilador do qmllint) do que velocidade, exceto nos itens 32 e 39.

32. **B — O tipo de mídia vai ao QML como texto e é comparado como texto em cada delegate.** O papel `kind` devolve `"video"`, `"audio"`, `"image"`, `"link"` ou `"folder"`, e a mesma função `kindName` está escrita três vezes (`filebrowser.cpp:43`, `homefeed.cpp:26` e o `switch` de `playlistmodel.cpp:110`). Cada frame e cada linha comparam strings três vezes (`previewable`, `icon`, `durationText`: `PlaylistInfo.qml:393–396` e `:424–427`, `FileBrowserPanel.qml:581–584` e `:610–613`). **Solução:** um enum para o QML, com valores começando em maiúscula (`Q_GADGET` com `QML_ELEMENT`/`QML_UNCREATABLE`, `enum Kind { None, Video, Audio, Image, Link, Folder }`, `Q_ENUM`), devolvido como número pelos três modelos, e `kind === MediaKind.Video` no QML: o AOT compila uma comparação de inteiros, e um nome errado vira erro do qmllint em vez de falso silencioso. O `kindName` que sobrar vira um `constexpr QLatin1StringView kindName(MediaKind)` único no `mediakind.h`.

33. **C — As ações do menu de item são strings.** `FileActions::run` (`fileactions.cpp:458–535`) compara a chave com 14 `QLatin1String`, tem duas `static const QStringList` (`kLocalOnly`, `kFilesOnly`), e `ItemActions.qml:49` faz `switch` no texto de `ask`. **Solução:** `enum class Action` e `enum class Ask` com `Q_ENUM` no `FileAction` (`key` e `ask` tipados), `run()` com `switch`, e `kLocalOnly`/`kFilesOnly` como `constexpr std::array<Action, N>` com `std::ranges::contains` (C++23). Hoje uma chave escrita errado não faz nada, sem aviso; com o enum, o compilador e o qmllint acusam.

34. **C — As janelas do trilho também são strings.** `HomeRail.qml:118–177` (`key: "player"`, …) e `Main.qml:1037–1044` (`key === "downloads" ? 1 : …`). Um `enum` em QML (`enum Window { ForYou, Folders, … }` no `HomeRail.qml`) basta, sem C++.

35. **B (correção) — Enums lidos de números sem conferir.** `DownloadManager::Quality(settings…toInt())` (`downloadmanager.cpp:130`), `Status(item.status)` e `Quality(item.quality)` (`:565–566`), `Destination(…)` e `Status(…)` (`reducemanager.cpp:710–711`): um número fora da faixa, vindo de outra versão ou de um arquivo estragado, vira um enum inválido que cai fora de todo `switch`. O `Preferences` confere à mão (`preferences.cpp:33–39`). **Solução:** um template só, S10.

36. **C — Os enums nos JSON como nomes, com o reflect-cpp.** `SavedDownload` e `SavedReduction` guardam `int status`/`int destination`/`int quality` ("// DownloadManager::Status."). O reflect-cpp lê e escreve enums pelo nome (`"Done"`), o que deixa o arquivo legível e imune a reordenar o enum. Cuidado: um arquivo antigo com números falharia a leitura inteira e iria para `.bad`. A leitura tem de tentar o formato novo e, se falhar, o antigo, como o `PositionBook` já faz com `OldPositions` (`positionbook.cpp:50`).

37. **C — Leitura de JSON por StateFile repetida em 7 classes.** `PlaylistLibrary`, `PositionBook`, `ThumbService`, `DownloadManager`, `ReduceManager`, `ViewTops` (e a migração do `playlist.json`) repetem o mesmo trecho: `exists()`, `load()`, `rfl::json::read<T, rfl::DefaultIfMissing>`, `setAside()`, e no `setSnapshot` um `Serializer` com `rfl::json::write`. **Solução:** `template <typename Saved> std::optional<Saved> readJson(StateFile&)` (lê, e põe de lado o que não leu) e `template <typename Make> void snapshotJson(StateFile&, Make make)`, num `src/jsonstate.h`. As opções do reflect-cpp ficam num lugar só, e cada classe perde umas 15 linhas.

38. **C — Listas fixas como `static const QByteArrayList` com `toLower()` a cada chamada.** `rawhandler.cpp:16` (25 extensões) e `heifhandler.cpp:40` (8 marcas). **Solução:** `constexpr std::array<std::string_view, N>` ordenado (`static_assert(std::ranges::is_sorted(kFormats))`) e `std::ranges::binary_search` sobre a extensão em minúsculas num buffer da pilha. Sem guarda de inicialização estática e sem heap, mas é pouco: o leitor só pergunta por arquivo aberto.

39. **B — `isAnimatedImage` e `isVectorImage` consultam o banco de MIME a cada chamada, e são lidas por getters de propriedade.** `mediakind.cpp:105` e `:117` não têm o cache que o `mediaKindOf` ganhou (`8d148eb`). Elas são chamadas por `PlayerSession::imageAnimated()`, `imageVector()` e `imageLong()` (esta chama as duas), que o QML relê a cada `imageChanged`. **Solução:** um template para os três, `template <typename T, typename Compute> T byExtension(QStringView name, Compute compute)`, com um cache estático por instância (cada lambda é um tipo, então cada função tem o seu cache e o seu mutex). Ou, mais simples, calcular os dois no `setImage` e guardar.

40. **C — A regra do decodificador (`vreduce::fits`) é aritmética pura, mas fica num `.cpp`.** `probe.cpp:27`. Como `constexpr` no header, com `static_assert` dos casos que importam (1080p60 de celular cabe, 1440p não, 120 fps não), a regra fica documentada e testada na compilação, e os chamadores (`playersession.cpp:631`, `reducemanager.cpp:405` e `:446`) a veem inline. S11.

41. **C — Uma fonte só para os níveis de miniatura e para o relógio.**
    - **Níveis:** `kLevels = {128, 256, 640}` (`thumbservice.cpp:45`) e a mesma escolha de nível escrita à mão em `DownloadsView.qml:278`, `HomeTile.qml:44` e `SceneThumbnail.qml:50`. Um `static constexpr int levelFor(int pixels)` no `ThumbService`, exposto ao QML, com `static_assert` sobre `kLevels`.
    - **Relógio "m:ss":** está escrito quatro vezes em C++ (`mediainfo.cpp:37`, `HomeFeed::clock` em `homefeed.cpp:111`, `duration` em `fileactions.cpp:96`, `scenepreview`) e três em QML (`pad`/`clock` em `PlaylistInfo.qml:50`, `FileBrowserPanel.qml:63`, `SceneThumbnail.qml:132`). O de `fileactions.cpp:96` tem um erro: usa `QTime(0, 0).addMSecs(int(ms))`, que dá a volta em 24 h (uma gravação de 25 h aparece como 1:00:00). Uma função C++ testada, exposta ao QML por um singleton, resolve os dois problemas.

## Threads: onde ficaria mais rápido

**Hoje:**
- **`ThumbService`:** 1 thread de decodificação (`LowPriority`) e 2 leitoras (`readers_`).
- **Uma thread cada:** `MediaIndex`, `DownloadManager` e `SeekPreview`.
- **`ReduceManager`:** 1 thread, e o pipeline com 4 `std::jthread` (entrada, decodificação, escala, escoamento). A decodificação usa 4 threads de quadro do FFmpeg e o `swscale` 2.
- **Pools de 1 thread:** `ScenePreview`, `LinkResolver`, e um por `StateFile`.
- **Pools maiores:** o `FileBrowser` com 2. O `folder_pool_` do `PlayerSession` e o `pool_` do `FileActions` não definem o máximo, então usam o padrão `idealThreadCount()`, que é 8 aqui.

Os itens 1 e 2 (a ordenação com `stat` e o `QImageReader` do `showImage`) continuam os maiores casos de trabalho na thread da interface.

42. **B — `QThread::LowPriority` não faz nada no Android.** O próprio `mediaindex.cpp:28` diz isso: no Linux, `SCHED_OTHER` tem uma prioridade estática só. As miniaturas decodificam enquanto a lista rola, e disputam CPU de igual para igual com a thread da interface e a de renderização. O que funciona é o nice por thread, que é o que o `Process.THREAD_PRIORITY_BACKGROUND` do Android faz. **Solução:** S9. Medir: quadros perdidos rolando a gaveta Masonry com miniaturas ainda por fazer (`QSG_RENDER_TIMING=1` no log), antes e depois.

43. **B — `HomeFeed::rebuild` roda na thread da interface** (`homefeed.cpp:205`). Ele agrupa as pastas de todo o índice, ordena por ordem natural (`:262`) e monta as listas, ao abrir a tela inicial e a cada volta do app. Com milhares de arquivos no celular, são dezenas de ms em cada abertura. **Solução:** montar numa thread a partir de cópias (`MediaIndex::media()`, as posições e as fontes das playlists são compartilhadas implicitamente e baratas de copiar) e publicar com `feedChanged`. Medir primeiro com `QElapsedTimer`.

44. **B — Apagar e "Informações" do menu de item rodam na thread da interface.**
    - **Apagar:** `deleteForGood` (`fileactions.cpp:671`) chama `QDir::removeRecursively`. Uma pasta com milhares de arquivos no FUSE trava a tela por segundos.
    - **Informações:** `info` (`:414–432`) chama `entryList` numa pasta para contar itens, e `QMimeDatabase().mimeTypeForFile(QFileInfo)` no modo padrão, que pode ler o conteúdo do arquivo.

    **Solução:** os dois no `pool_` que o `FileActions` já tem, com o `busy` que ele já expõe. Renomear uma pasta é uma chamada de sistema só e pode ficar.

45. **C (correção) — Pools sem máximo.** O comentário do `FileActions::pool_` diz "one paste at a time", mas o construtor não chama `setMaxThreadCount(1)` (`fileactions.cpp:178`): duas colagens rodam juntas. O `folder_pool_` do `PlayerSession` lista até 8 pastas no FUSE ao mesmo tempo. **Solução:** `setMaxThreadCount(1)` e `(2)`, como o `FileBrowser` (`filebrowser.cpp:296`).

46. **B — A partida lê e analisa os JSON na thread da interface, antes do QML.** O `facts.json` tem até 20 000 fatos (`thumbservice.cpp:157`); o `playlists.json` e o `positions.json` também são lidos ali. **Solução:** ler o `facts.json` numa thread, em paralelo com o carregamento do QML, que é a parte longa da partida. O `ThumbService` já sabe responder "desconhecido" e emitir `factsChanged` depois. Medir do início do processo até o primeiro quadro, com e sem.

47. **C — Um pool de escrita por `StateFile`.** São 7 arquivos, cada um com o seu `QThreadPool` de 1 thread (`statefile.cpp:32`). Um pool estático compartilhado, de 1 thread, serve a todos: cada arquivo já grava o retrato mais novo, e as escritas são pequenas.

48. **C — O redutor: medir mais threads de decodificação.** `decode_threads = 4` (`pipeline.hpp:27`, `FF_THREAD_FRAME`) e o `swscale` com 2 (`scale.hpp:37`). O próprio levantamento diz que a conversão é limitada pela decodificação na CPU (~0,6× tempo real em 4K60). Testar 6 threads de decodificação (o threading por quadro também usa os núcleos pequenos) e 3 de escala, num 4K60 de amostra. O custo: cada thread a mais segura um quadro 4K decodificado (~12 MB), e o lmkd é o que mata conversões longas.

49. **C — O nome do decodificador no Info.** `mediainfo.cpp:319` enumera o `MediaCodecList` por JNI na primeira vez que o painel abre, na thread da interface, e depois guarda o resultado. Pode ser aquecido numa thread logo na partida.

## WebP na Adreno

**A Adreno 610 não decodifica WebP.** GPUs não decodificam imagens. O WebP com perda é um quadro-chave de VP8, e o decodificador VP8 deste celular é de software (`c2.android.vp8`, conferido em 2026-10-18). O `ImageDecoder` do Android também decodifica WebP com a `libwebp`, na CPU. A decodificação fica na CPU, e lá já está bem servida: a `libwebp.a` do vcpkg que vai no APK tem NEON (133 símbolos `*NEON*`) e o suporte a threads compilado (`WebPGetWorkerInterface`). O que dá para passar à Adreno é o que vem **depois** da decodificação:

50. **B — Atlas e lotes de desenho nas listas (medir primeiro).** As páginas de 128 e 256 (vistas Lista e Dupla) são pequenas o bastante para o atlas de texturas do Qt Quick, onde dezenas de miniaturas viram uma textura só e saem em poucos lotes de desenho. Para o driver da Adreno, isso conta mais que bytes. O `ThumbResponse::textureFactory` usa `QQuickTextureFactory::textureFactoryForImage` (`thumbservice.cpp:618`); conferir no Qt 6.12 se essa fábrica cria a textura com `TextureCanUseAtlas` e qual o limite de tamanho do atlas (`QSG_ATLAS_SIZE_LIMIT`). **Medir:** `QSG_RENDERER_DEBUG=render` (lotes por quadro) rolando cada vista, e conferir que o anel, o `ExtBadge` e as barras não quebram o lote miniatura por miniatura.

51. **B — Mandar YUV para a GPU, e não RGBA.** O `WebPDecodeYUVInto` entrega os planos como estão no arquivo: Y inteiro e U/V a um quarto, 1,5 byte por pixel contra 4. Isso pula a passada YUV→RGB na CPU e corta o envio e a memória de textura em 2,7×; a Adreno converte num fragment shader (BT.601 de faixa limitada, a do VP8). Pela API pública: um `QQuickItem` com `QSGGeometryNode` e um `QSGMaterial`/`QSGMaterialShader` próprios (públicos no Qt 6; shaders pelo `qt_add_shaders`, em `.qsb`) e três texturas R8. Daria também pondo os planos num `QVideoFrame` `Format_YUV420P` e entregando ao `QVideoSink` de um `VideoOutput` (o Qt Multimedia converte na GPU), mas um `VideoOutput` por miniatura é pesado. O custo é alto: um item próprio no lugar do `Image`, perdendo o cache de pixmaps e o `sourceSize`. Só vale se o perfil mostrar a conversão e o envio (o item 22, `RGBX8888`, tira antes uma passada de conversão).

52. **— As texturas comprimidas (ETC2/ASTC) continuam a alavanca maior de memória da GPU.** Ver a seção "Pesquisa: OpenGL ES" acima. O WebP fica como formato do disco e o `.ktx` como o da GPU.

53. **C — Reduzir as páginas com `libyuv`, em NEON.** `fitted()` (`thumbservice.cpp:106`) usa `QImage::scaled(…, Qt::SmoothTransformation)`, um caminho genérico. A `libyuv` já está no `vcpkg_installed` como dependência de outro port, e o `ARGBScale(…, kFilterBox)` dela em NEON reduz 640 → 256 → 128 várias vezes mais rápido. Para usar, entraria no `vcpkg.json` e no link. Combina com o item 24 (reduzir a de 256, não a de 640, para fazer a de 128).

## Próximos passos, em ordem

1. **Item 27 / S8 (PCH nos módulos QML):** o maior ganho de build que sobrou; cada edição de `.qml` cai de ~20 s para ~5 s.
2. **Item 30:** o `format` só nos arquivos que mudaram (~4 s em todo build).
3. **Itens 42 / S9 e 45:** a prioridade das threads de fundo e o máximo dos pools, poucas linhas cada.
4. **Itens 44 e 43:** apagar, Informações e o `HomeFeed` fora da thread da interface.
5. **Itens 32 e 35 / S10:** o enum de tipo de mídia no QML e os enums conferidos.
6. **Itens 50 e 22:** medir os lotes e a conversão de textura antes de qualquer coisa maior na GPU (51, 52).

## O que não é gargalo (conferido)

- Listagem do navegador: em threads (`FileBrowser::list`, `QThreadPool` de duas), com contador de geração.
- `MediaIndex`: varredura numa thread própria, uma de cada vez.
- `StateFile`: só o retrato é copiado na thread da interface; o JSON e a escrita vão para outra thread (exceto o item 5, que é o retrato do `ThumbService`).
- Miniaturas: páginas lidas e feitas em threads, pedidos cancelados quando saem da tela.
- Os `.cpp` do rcc (17 por build): 0,9 s de mediana, sem headers do Qt; o Qt já os deixa fora da PCH e do unity, e está certo.
- A decodificação do WebP: NEON e threads compilados na `libwebp` do APK (item 50 e seguintes falam do que vem depois dela).
- O link do app depois do S2: 48 s no build `-max` (eram 114–140 s).
