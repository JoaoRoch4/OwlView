# Gargalos e otimizações (levantamento de 2026-10-25)

Leitura do código em `main` (`6af931b`) e, para a compilação, o `.ninja_log` e o `compile_commands.json` do `build-max/` e as estatísticas do ccache; o app em si não foi medido no celular: cada item diz onde está, o que custa, quando aparece e o que fazer. Prioridade: **A** (trava a interface ou custa minutos), **B** (custo perceptível em listas grandes), **C** (pequeno, de passagem). Antes de mudar um item A ou B, medir no celular (o log do app, ou um `QElapsedTimer` em volta do trecho).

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

## O que não é gargalo (conferido)

- Listagem do navegador: em threads (`FileBrowser::list`, `QThreadPool` de duas), com contador de geração.
- `MediaIndex`: varredura numa thread própria, uma de cada vez.
- `StateFile`: só o retrato é copiado na thread da interface; o JSON e a escrita vão para outra thread (exceto o item 5, que é o retrato do `ThumbService`).
- Miniaturas: páginas lidas e feitas em threads, pedidos cancelados quando saem da tela.
