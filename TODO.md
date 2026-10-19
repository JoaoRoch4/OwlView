# TODO

Pendências do player, na ordem em que vão ser feitas. Marque `[x]` ao concluir e anote a data.

## Agora

- [ ] **Reduzir vídeos acima de 1080p60** (pedido em 2026-10-18, a partir do VideoReducer, `~/VideoReducer`). O decodificador de hardware do SM6115 vai até 1920×1088 e 489.600 macroblocos/s (1080p60); acima disso o FFmpeg do Qt cai para a CPU sem avisar e o vídeo trava. Decisões do usuário:
  - **Ao abrir** um vídeo local que não cabe, o app pergunta; recusar toca o original como hoje e não pergunta de novo para aquele arquivo. Também **"Reduzir para 1080p" no menu do item** (segurar o arquivo).
  - **Onde salvar**, num menu a cada vez: ao lado do original (`nome [1080p].mp4`), substituir o original (que vai para a lixeira do Android; se a lixeira recusar, fica ao lado e avisa) ou numa pasta própria (`Movies/Reduzidos`). Nos dois que guardam a cópia o app lembra o par, e abrir o original toca a cópia sem perguntar. Ao terminar, se o original estiver tocando, troca para a cópia no mesmo ponto.
  - **Até 60 fps**, como o `vreduce` (cerca de 0,6× o tempo real: 10 min de vídeo levam uns 15–17 min).
  - **Aba "Conversões"** própria na gaveta da esquerda (fila, progresso, cancelar, tocar), e notificação de um serviço em primeiro plano (`mediaProcessing` no Android 15+, `dataSync` antes).
  - **Motor:** o núcleo do `vreduce` copiado e adaptado em `src/reduce/` (MIT), sem o HTTP nem o deblocking adaptativo, lendo por `QFile` (caminhos e `content://`), MP4 comum em vez de fragmentado, contra o FFmpeg que o Qt já põe no APK (libavcodec 63.1, a mesma ABI do FFmpeg 9.0 do Termux, cujos cabeçalhos ficam em `third_party/ffmpeg/`) e o `libmediandk` do NDK; encoder `c2.qti.avc.encoder` em CBR.
  - **Fora:** AV1 e VP9 acima de 1080p60 (o FFmpeg do Qt não tem decodificador em software para eles; seria o dav1d).
  - *(Compilado e instalado pelo usuário em 2026-10-18 com `--max-optimization`. No celular, 5 conversões para `Movies/Reduzidos` deram certo: MP4 com H.264 High e AAC, lado curto de 1080 (1440×1080, 1296×1080, 1920×1080, 1080×1216 em pé, 1080×1080), 24 e 30 fps, e a taxa no alvo do CBR, 3,0 Mb/s para 1440×1080.)*
  - Falta: "ao lado do original" e "substituir" (a lixeira e a troca de nome), um vídeo de 60 fps, um vídeo gravado em pé pelo celular (conferir a rotação com `ffprobe -show_streams`), a troca para a cópia no meio da reprodução, a notificação, cancelar no meio e fechar o app no meio.
- [ ] **Adicionar pasta à playlist.** *(Feito em 2026-10-15. Testado: escolher a Movies parecia não fazer nada, porque o Qt levava mais de 17 s para listar 100 vídeos, sem nenhum aviso, e o app foi fechado antes. Agora é uma consulta só ao Android; falta testar de novo.)* Um botão de pasta no painel da playlist abre o seletor de pastas do Android; os vídeos e áudios da pasta entram no fim da lista, em ordem de nome. A lógica (listar a pasta pelo URI `content://` da árvore, filtrar por tipo) fica em C++ no `PlaylistModel`/`PlayerSession`.
- [ ] **Tradução para português (pt_BR)** *(pedida em 2026-10-16 junto com o Material; o Material foi feito, a tradução não)*: `qsTr`/`tr` em todos os textos (faltam "No Track", "Track %1" em `TracksOptions.qml` e os nomes das tags em `MediaInfo`, que vêm do `metaDataKeyToString`); `qt_add_translations` + `LinguistTools` no CMake (conferir se acha o lupdate pelo `QT_HOST_PATH` no build Android); preencher o `.ts` por script; `QTranslator` no `main.cpp` antes de carregar o QML, mais o catálogo `qt` do próprio Qt (existe no Termux; no Android falta baixar `qttranslations`); no `run-termux.sh`, `LANG` a partir de `getprop persist.sys.locale`; conferir o idioma do celular.
- [ ] **Revisão do código das mudanças de 2026-10-16** (navegador, imagens, prévias, layouts): a revisão por agentes não rodou (limite de sessão). Pontos a olhar: threads e JNI do `ScenePreview`/`SeekPreview`/`FrameGrabber`, a regra C++/QML nos QML novos, o volume compartilhado entre as duas barras.
- [ ] **Tema preto e cinza-escuro.** *(Feito em 2026-10-15: `#121212`; falta ver no celular.)* Trocar o azul-marinho (`#09102B`) por preto/cinza-escuro, como nos prints do outro player, combinando com o painel translúcido. Vira o tema padrão (`Config.qml`).
- [ ] **Tudo na última versão estável** (pedido em 2026-10-17: "põe tudo na versão final"; sem beta nem RC). Uma fase por vez, cada uma com um build no celular e um na nuvem, e o mesmo número nos dois lados (SDK do Termux pelo `sdkmanager` do container, `CMakeLists.txt`/presets e `build-apk.yml`). Os detalhes ficam no `CLAUDE.md`, em "Versions".
  - [x] **JDK 25** (`c5f841d`, `a2aa196`): o Gradle do celular roda no `openjdk-25` do Termux (`JAVA_HOME` no `buildApk.py`), e a nuvem no Temurin 25. Os dois builds passaram. O `java` padrão do Termux continua 21, e o container já era 25.
  - [x] **Servidores de linguagem do container** (dotfiles `936784d`): kotlin-lsp 263.7084.0, tirado do `.vsix` do VS Code porque essa versão não tem pacote avulso, e o jdtls snapshot 1.63.0-202610161536. Os dois responderam ao `initialize` do LSP.
  - [ ] **Gradle e SDK** (`08f22e5`): AGP 9.4.1, Gradle 9.8.1 (`android/gradle/wrapper`, que vale sobre o 9.5.1 do Qt), androidx.core 1.19.1, BOM do Kotlin 2.4.21, compileSdk `android-37.1` fixado no CMake, build-tools 37.0.0, e as Actions checkout v7, setup-java v6, cache v6 e upload-artifact v7. Falta o resultado dos builds no celular e na nuvem.
  - [x] **vcpkg:** nada a mudar. fmt 12.2.0, reflect-cpp 0.25.0, yyjson 0.13.0 e CTRE 3.11.0 já são as versões do vcpkg mais recente e dos próprios projetos (conferido em 2026-10-17).
  - [ ] **NDK r29 → r30** (`30.0.16248370`), por último e sozinho. O r30 traz um LLVM mais novo (`clang-r574158c`) que o clang 21.1.8 do Termux, que compila no lugar dele. Só o build no celular mostra se os cabeçalhos do r30 funcionam com o clang 21; a nuvem usa o clang do próprio NDK. Passos:
    - instalar pelo `sdkmanager` e rodar `~/android-sdk/termux-patch-ndk.sh`;
    - mudar o `ANDROID_NDK_ROOT` do preset `android` e o `NDK_VERSION` do `build-apk.yml`;
    - esperar recompilar tudo, inclusive as bibliotecas do vcpkg.
    Manter o r29 instalado, para voltar só trocando o preset.
  - Já estavam na última: Qt 6.12.0, youtubedl-android 0.18.1, install-qt-action v4, claude-code-action v1, o Kotlin do Termux (2.4.21). O targetSdk já era 37, o padrão do Qt 6.12.
  - **Fora, de propósito:**
    - as cmdline-tools do celular ficam na 22.0, porque da 23 em diante o `sdkmanager` vira um binário x86_64;
    - nada de `pkg upgrade` geral no Termux, porque o Qt do Termux tem de continuar igual ao Qt para Android e ao androiddeployqt compilado aqui.
- [x] **Investigar a tela vermelha com Vulkan** (concluído em 2026-10-15). Com `QQuickWindow::setGraphicsApi(Vulkan)` a interface desenhava, mas a área do vídeo ficava vermelha (2026-10-14).
  - **Causa, pelo código-fonte do Qt Multimedia 6.12** (`ffmpeg/android/qffmpeghwaccel_mediacodec.cpp`): com decodificação por hardware, cada quadro do MediaCodec chega por uma `SurfaceTexture` ligada a uma textura `ExternalOES` (`attachToGLContext`, `updateTexImage`), que só existe em OpenGL ES. No Vulkan não há contexto GL, a textura nunca recebe o quadro e sai lixo (vermelho). O Qt não tem caminho Vulkan para isso (QTBUG-132174).
  - **Conclusão:** com Vulkan o vídeo só funcionaria decodificando por software, e no aparelho isso fica ruim: no experimento de 2026-10-15 uma abertura caiu por acaso para software (sem o decodificador `c2.qti` no log) e o usuário achou "horrível", contra a outra, por hardware, "muito melhor". Fica OpenGL ES com MediaCodec, o padrão.

## Testar no celular

A versão com a posição ao reabrir e a pasta numa consulta só (2026-10-15) está instalada. Confirmado: a rotação de vídeo deitado e o `<<` aparecendo.

- [ ] A playlist volta ao reabrir o app, pausada na posição em que parou. *(Não voltava: o seek era feito enquanto o Qt ainda carregava o arquivo e se perdia, e a pausa seguinte apagava a posição salva. Corrigido em 2026-10-15; as posições salvas antes disso foram apagadas pelo bug.)*
- [ ] O botão `<<` aparece por 4 s quando um vídeo retomado começa a tocar, e volta ao começo. *(Visto aparecendo em 2026-10-15; falta tocar nele.)*
- [ ] Painel da playlist: visual em retrato e em paisagem, miniaturas, duração, arrastar pela alça `≡`.
- [ ] Vídeo em pé não gira; em tela cheia continua em retrato.
- [ ] A tela não apaga enquanto um vídeo toca (antes apagava no meio, pela inatividade); pausado, volta a apagar normalmente.
- [ ] Aba **Info** (engrenagem → Info): decodificador, quadros, codec, resolução, taxa de bits com unidade, tags, API gráfica; painel translúcido como o da playlist, legível também no tema claro. Abrir o mesmo vídeo normal e com `--es devArgs "--scratch --sw-decode <url>"`: o Decoder deve dizer "Hardware (MediaCodec c2.qti…)" no primeiro e "Software (FFmpeg)" no segundo; se o segundo disser hardware, tirar a condição `handleType()` de `MediaInfo::watchFrames()`.
- [ ] **Navegador de arquivos** (2026-10-16): abrir pelo "Click here", pelo menu ou pelo + da playlist; na primeira vez ligar "Acesso a todos os arquivos" no Android e voltar; atalhos (Storage, Movies…), ↑, tocar numa pasta abre na árvore, segurar uma pasta mostra só ela, + adiciona arquivo ou pasta, tocar num arquivo toca. Miniaturas aparecendo nas linhas.
- [ ] **Imagens** (GIF, JPEG, PNG, WebP): abrir uma foto (fica no lugar do vídeo, em pé conforme o EXIF), um GIF e um WebP animados; adicionar uma pasta com fotos; passar de imagem para vídeo com o gesto de lado.
- [ ] **Prévia de cenas** (segurar a miniatura de um vídeo, como no IBH): cenas de 10 em 10% a cada 0,2 s, com a barra e o tempo; soltar volta a miniatura; a segunda vez no mesmo vídeo é instantânea. Na playlist e no navegador.
- [ ] **Tema cinza** (2026-10-16, no lugar do verde): destaques, ícones, brilho da barra; item atual em branco.
- [ ] **Estilo Material**: menus, abas das configurações (linha que desliza), botões e barra de controles do mesmo tamanho de antes.
- [ ] **Barra de controles em pé** (2026-10-16, compilada e instalada pelo usuário): barra de progresso na largura toda com os tempos embaixo; uma linha com ☰, velocidade (lista), anterior, play, próximo, volume (barra vertical ao tocar), ⚙, tela cheia e playlist. Deitado, o layout de antes com barras mais grossas.
- [ ] **Playlist como gaveta da direita** (2026-10-16), com busca, ordenar (nome, duração) e lixeira (pede confirmação). Navegador com busca e ordenar (nome, data, tamanho). Botão "i" no lugar da engrenagem; o painel só tem o Info (abas Tracks e Theme removidas).
- [ ] **Prévia ao arrastar a barra de progresso:** bolha com o quadro e o tempo acima do dedo; o vídeo só pula ao soltar.
- [ ] **Janela de URL** cabendo na tela, com o teclado já aberto; Enter abre o link.
- [ ] **Vídeo em pé não entra em tela cheia sozinho**, e sai dela se a tela cheia tinha sido automática.
- [ ] Miniaturas pegando o quadro do começo do vídeo (100 ms, mudança do usuário).
- [ ] Depois dos testes: push dos commits para o `qtmobilemedia`.

## Depois

- [x] **Preview na barra de busca** (feito em 2026-10-16: `SeekPreview`; falta testar no celular, ver acima).
- [ ] **Aba Info para imagens:** com uma imagem aberta ela diz "Nothing playing"; mostrar nome, formato, resolução e tamanho (`MediaInfo` olha só o player).
- [ ] **Tocar numa imagem animada** (GIF/WebP) pausar e continuar a animação; hoje o toque só mostra os controles.
- [ ] **Prévias no build do Termux:** a prévia de cenas e a da barra de busca só existem no Android (`FrameGrabber`); no Termux:X11 a bolha mostra só o tempo.
- [ ] **GPU no build do Termux:** com VirGL o app aborta ("stack corruption detected"); hoje roda por software.
- [ ] **`fmt` e `reflectcpp`** (vcpkg): o `fmt` está linkado mas não é usado; o `reflectcpp` é compilado mas não linkado (exige C++20). Usar ou tirar do `vcpkg.json`.
- [ ] **Ideias da conversa de 2026-10-16, não decididas:** desfoque de verdade atrás dos painéis (`MultiEffect`, medir na GPU), playlist e posições em SQLite (`Qt Sql`) se a lista crescer, Kirigami (KF6; no APK teria de ser compilado com o NDK).
- [x] **`yt-dlp` embutido no app, fase 1: tocar links** (2026-10-16, `LinkResolver`): um link do YouTube (e de outros sites) colado na janela de URL é resolvido e toca; título e duração vão para a playlist. Testado no celular: 29,5 s para resolver, tocou.
- [ ] **YouTube em HD:** hoje vem 360p (formato 18, o único com vídeo e áudio juntos). Opções: uma playlist HLS local juntando as URLs de vídeo e áudio (o FFmpeg do Qt tem HLS, não DASH); ou trocar o player pelo libmpv (sugestão do usuário: o mpv já integra o yt-dlp e toca vídeo e áudio separados).
- [ ] **Resolver mais rápido:** 29,5 s por link. Ver onde vai o tempo (Python subindo, YouTube, desafios de JavaScript no QuickJS) e se `--extractor-args` ou outro cliente do YouTube ajudam.
- [x] **Baixar com o yt-dlp** (fase 2, 2026-10-16): aba Downloads na gaveta de arquivos (`DownloadManager`, thread própria, um por vez), progresso pelo callback do `execute` (`YtDlpLines.java`). Falta testar no celular (o callback de progresso e o `--print-to-file` só foram vistos com um yt-dlp falso no Xvfb).
- [x] **Downloads em HD, serviço, "baixar o que está tocando", lista salva** (2026-10-17). Falta testar no celular: HD com junção pelo FFmpeg, a notificação (pedido de permissão no Android 13+), o download seguindo com a tela apagada, e retomar a fila depois de reabrir o app.
- [x] **Liberar os Firefox** (feito em 2026-10-17): em 2026-10-16 eu os suspendi à mão (`pm suspend`) durante um build que morreu; conferir com Shizuku/adb e rodar `pm unsuspend` em `org.mozilla.firefox`, `firefox_beta`, `fenix` e `focus`, e voltar `settings put system high_performance_mode_on 0`.
- [ ] **Miniatura de links:** usar a `thumbnail` que o yt-dlp devolve (baixar com `QNetworkAccessManager` para o cache de miniaturas).
- [ ] **yt-dlp no build do Termux:** `pkg install yt-dlp` (o `yt-dlp-ejs` já está instalado).
- [ ] **Miniaturas de links `http`:** o Android bloqueia o download sem criptografia que o `MediaMetadataRetriever` faz (o FFmpeg toca normalmente). Liberar cleartext no manifest ou tirar a miniatura pelo FFmpeg.
- [ ] **Vídeos em pé:** a barra de controles é empurrada para baixo e a última linha fica cortada (problema conhecido, de antes do projeto). O layout em pé de 2026-10-16 pode ter resolvido; conferir.
- [ ] **Queda silenciosa para software:** se o decodificador por hardware estiver ocupado na abertura (reinício logo depois de fechar o app à força), o FFmpeg decodifica por software sem avisar e o vídeo engasga. Ver se dá para detectar (pelo log do MediaCodec ou pelo formato dos quadros, como a aba Info já faz em `MediaInfo`) e tentar de novo.
- [ ] **Emacs e ranger do Termux** configurados para a pasta do projeto.
- [ ] **Menu de contexto, testar no celular** (2026-10-17): lixeira (atualização direta do `is_trashed` ou o diálogo do Android), abrir no Files (ColorOS), recortar/copiar/colar, o menu da playlist com Baixar, e o copiar do Info. No build do Termux, a lixeira (`QFile::moveToTrash`) não moveu nem avisou: investigar com o log novo (`trash: … -> …`).
- [ ] **Toque, testar no celular** (2026-10-17): a vibração ao abrir o menu, o menu ao segurar o vídeo pausado, arrastar para o lado para buscar (e o deslize rápido ainda trocando de vídeo), puxar das bordas (faixa de 200 dp no meio, com a navegação por gestos), puxar de baixo, a inércia das listas, as novas ordenações da playlist.
- [ ] **Preview de QML** (`./buildApk.py --preview`): confirmar no Termux:X11 que salvar um `.qml` recarrega o app aberto.
