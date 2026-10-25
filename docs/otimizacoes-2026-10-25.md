# Gargalos e otimizações (levantamento de 2026-10-25)

Leitura do código em `main` (`6af931b`), sem medir no celular: cada item diz onde está, o que custa, quando aparece e o que fazer. Prioridade: **A** (trava a interface ou custa minutos), **B** (custo perceptível em listas grandes), **C** (pequeno, de passagem). Antes de mudar um item A ou B, medir no celular (o log do app, ou um `QElapsedTimer` em volta do trecho).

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

## O que não é gargalo (conferido)

- Listagem do navegador: em threads (`FileBrowser::list`, `QThreadPool` de duas), com contador de geração.
- `MediaIndex`: varredura numa thread própria, uma de cada vez.
- `StateFile`: só o retrato é copiado na thread da interface; o JSON e a escrita vão para outra thread (exceto o item 5, que é o retrato do `ThumbService`).
- Miniaturas: páginas lidas e feitas em threads, pedidos cancelados quando saem da tela.
