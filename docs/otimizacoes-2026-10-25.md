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

## O que não é gargalo (conferido)

- Listagem do navegador: em threads (`FileBrowser::list`, `QThreadPool` de duas), com contador de geração.
- `MediaIndex`: varredura numa thread própria, uma de cada vez.
- `StateFile`: só o retrato é copiado na thread da interface; o JSON e a escrita vão para outra thread (exceto o item 5, que é o retrato do `ThumbService`).
- Miniaturas: páginas lidas e feitas em threads, pedidos cancelados quando saem da tela.
