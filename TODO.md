# TODO

Pendências do player, na ordem em que vão ser feitas. Marque `[x]` ao concluir e anote a data. Atualizado em 2026-10-23 (`main` = `5f7930b`, igual ao `origin`).

## Agora

- [ ] **Reduzir vídeos acima de 1080p60** (pedido em 2026-10-18, a partir do VideoReducer, `~/VideoReducer`). O decodificador de hardware do SM6115 vai até 1920×1088 e 489.600 macroblocos/s (1080p60); acima disso o FFmpeg cai para a CPU sem avisar e o vídeo trava. Decisões do usuário:
  - **Ao abrir** um vídeo local que não cabe, o app pergunta; recusar toca o original como hoje e não pergunta de novo para aquele arquivo. Também **"Reduzir para 1080p" no menu do item** (segurar o arquivo), e a pergunta depois de um download pesado (2026-10-20).
  - **Onde salvar**, num menu a cada vez: ao lado do original (`nome [1080p].mp4`), substituir o original (que vai para a lixeira do Android; se a lixeira recusar, fica ao lado e avisa) ou numa pasta própria (`Movies/Reduzidos`). Nos dois que guardam a cópia o app lembra o par, e abrir o original toca a cópia sem perguntar. Ao terminar, se o original estiver tocando, troca para a cópia no mesmo ponto.
  - **Até 60 fps**, como o `vreduce` (cerca de 0,6× o tempo real: 10 min de vídeo levam uns 15–17 min).
  - **Aba "Conversões"** própria na gaveta da esquerda (fila, progresso, cancelar, tocar), e notificação de um serviço em primeiro plano (`mediaProcessing` no Android 15+, `dataSync` antes).
  - **Motor:** o núcleo do `vreduce` copiado e adaptado em `src/reduce/` (MIT), sem o HTTP nem o deblocking adaptativo, lendo por `QFile` (caminhos e `content://`), MP4 comum em vez de fragmentado, contra o FFmpeg próprio do app (vcpkg, desde 2026-10-20; antes o que o Qt põe no APK, com cabeçalhos em `third_party/ffmpeg/`) e o `libmediandk` do NDK; encoder `c2.qti.avc.encoder` em CBR.
  - **Fora:** VP9 acima de 1080p60. O AV1 agora tem o dav1d no FFmpeg próprio, mas a redução ainda não foi testada com ele.
  - *(Compilado e instalado pelo usuário em 2026-10-18 com `--max-optimization`. No celular, 5 conversões para `Movies/Reduzidos` deram certo: MP4 com H.264 High e AAC, lado curto de 1080 (1440×1080, 1296×1080, 1920×1080, 1080×1216 em pé, 1080×1080), 24 e 30 fps, e a taxa no alvo do CBR, 3,0 Mb/s para 1440×1080.)*
  - Falta: "ao lado do original" e "substituir" (a lixeira e a troca de nome), um vídeo de 60 fps, um vídeo gravado em pé pelo celular (conferir a rotação com `ffprobe -show_streams`), a troca para a cópia no meio da reprodução, a notificação, cancelar no meio e fechar o app no meio. E a velocidade com o FFmpeg com NEON (a linha da conversão dizia "0.62×" com o do Qt).
- [ ] **FFmpeg próprio** (2026-10-20, vcpkg, com NEON, dav1d, libvpx, libxml2 e OpenSSL; `ports/ffmpeg/`). O APK do `build-max/` de 2026-10-20 16:46 já tem o `libavcodec.so` com `--enable-asm`. Falta no celular: tocar com MediaCodec (aba Info dizendo "Hardware"), https, um AV1 e um VP9 por software, e a velocidade da redução contra a de antes. O `build/` comum ainda tem o FFmpeg com `--disable-asm` até o próximo build nele.
- [ ] **Adicionar pasta à playlist.** *(Feito em 2026-10-15. Testado: escolher a Movies parecia não fazer nada, porque o Qt levava mais de 17 s para listar 100 vídeos, sem nenhum aviso, e o app foi fechado antes. Agora é uma consulta só ao Android; falta testar de novo.)* Hoje pelo + do navegador de arquivos (`PlayerSession::addPath`); os vídeos, áudios e imagens da pasta entram no fim da lista, em ordem natural de nome.
- [ ] **Tradução para português (pt_BR)** *(pedida em 2026-10-16 junto com o Material; o Material foi feito, a tradução não)*: `qsTr`/`tr` em todos os textos (inclusive os que o C++ já entrega escritos: `MediaInfo`, `FileActions::actionsFor`, `DownloadManager`, `ReduceManager`, e os nomes das tags, que vêm do `metaDataKeyToString`); `qt_add_translations` + `LinguistTools` no CMake (conferir se acha o lupdate pelo `QT_HOST_PATH` no build Android); preencher o `.ts` por script; `QTranslator` no `main.cpp` antes de carregar o QML, mais o catálogo `qt` do próprio Qt (existe no Termux; no Android falta baixar `qttranslations`); no `run-termux.sh`, `LANG` a partir de `getprop persist.sys.locale`; conferir o idioma do celular.
- [ ] **Prévia ao segurar: slide ou play, e a GPU com o vídeo pausado** (pedido em 2026-10-24, cortado pelo limite de uso antes de começar): nas Settings, escolher se segurar uma miniatura mostra os quadros em sequência (o slide de hoje, `ScenePreview`) ou toca o vídeo; e, com o vídeo principal pausado, usar o decodificador de hardware (GPU/MediaCodec, OpenGL ES como o player) para essa prévia e para as miniaturas, em vez da CPU. O usuário citou o projeto dele em imgui que faz isso com Vulkan. A pesquisa (Qt 6.12 FFmpeg, `MediaMetadataRetriever`, MediaCodec do NDK) não chegou a rodar. A opção entra no painel Settings (Tarefa 9 do plano do handoff).
- [ ] **Auditoria de C++ moderno** (pedida em 2026-10-24, cortada pelo limite de uso): onde `enum class`, `std::variant` com `std::visit`, `constexpr` e templates simplificam ou aceleram `src/` (por exemplo o ler/validar/gravar JSON repetido em volta do `StateFile`, os quatro plugins de imagem, os auxiliares de JNI). Sem quebrar o que o QML lê (`Q_ENUM` com maiúscula e os números já salvos).
- [ ] **Revisão do código das mudanças de 2026-10-16 em diante** (navegador, imagens, prévias, layouts; e as grandes de 2026-10-18 a 20: `ThumbService`, `StateFile`, redesenho, redução, plugins de imagem): a revisão por agentes não rodou (limite de sessão). Pontos a olhar: threads e JNI do `ScenePreview`/`SeekPreview`/`FrameGrabber`/`ThumbService`, a regra C++/QML nos QML novos, os plugins de imagem com arquivos ruins.
- [x] **Tudo na última versão estável** (pedido em 2026-10-17: "põe tudo na versão final"; sem beta nem RC; concluído em 2026-10-20). Os detalhes ficam no `CLAUDE.md`, em "Versions".
  - [x] **JDK 25** (`c5f841d`, `a2aa196`): o Gradle do celular roda no `openjdk-25` do Termux (`JAVA_HOME` no `buildApk.py`), e a nuvem no Temurin 25.
  - [x] **Servidores de linguagem do container** (dotfiles `936784d`): kotlin-lsp 263.7084.0 e jdtls snapshot 1.63.0-202610161536.
  - [x] **Gradle e SDK** (`08f22e5`): AGP 9.4.1, Gradle 9.8.1, androidx.core 1.19.1, BOM do Kotlin 2.4.21, compileSdk `android-37.1`, build-tools 37.0.0, Actions novas. Os builds da nuvem passaram (por último o 39454654390) e o celular fez o APK do `build-max/` em 2026-10-20.
  - [x] **vcpkg:** nada a mudar (conferido em 2026-10-17).
  - [x] **NDK r29 → r30** (`30.0.16248370`, `8308406`, 2026-10-20) junto com o **minSdk 36**: presets `android`/`android-ci`, `build-apk.yml` e o triplet `triplets/arm64-android36.cmake`. Compilou no celular (clang 21.1.8 do Termux) e na nuvem. O r29 continua instalado.
  - **Fora, de propósito:** cmdline-tools 22.0 no celular (da 23 em diante o `sdkmanager` vira x86_64); nada de `pkg upgrade` geral no Termux (o Qt do Termux tem de continuar igual ao Qt para Android e ao androiddeployqt compilado aqui).
- [x] **Investigar a tela vermelha com Vulkan** (concluído em 2026-10-15): o quadro do MediaCodec chega por uma `SurfaceTexture` `ExternalOES`, só em OpenGL ES (QTBUG-132174). Com Vulkan só por software, que no aparelho fica ruim. Fica OpenGL ES com MediaCodec.

## Em aberto (decisões do usuário)

- [ ] **PR #2 (draft)** `claude/confident-mayer-f6bbsc`: build para Linux desktop (preset `linux`). Testado só num container de nuvem; falta no PC do usuário e conferir que o preset `android` ainda configura no Termux. Decidir o destino dele.
- [ ] **PC novo, fase A** (`docs/superpowers/plans/2026-10-20-pc-workflow-fase-a.md`, 12 tarefas; design em `docs/superpowers/specs/2026-10-19-pc-workflow-design.md`): design aprovado em 2026-10-20, **o plano ainda não**. Nenhuma tarefa começou. Não começar sem a aprovação.

## Testar no celular

O APK do `build-max/` (2026-10-20, com tudo até `5f7930b`) foi feito no celular. Confirmado antes: a rotação de vídeo deitado e o `<<` aparecendo.

- [ ] A playlist volta ao reabrir o app, pausada na posição em que parou. *(Não voltava: o seek era feito enquanto o Qt ainda carregava o arquivo e se perdia, e a pausa seguinte apagava a posição salva. Corrigido em 2026-10-15.)*
- [ ] O botão `<<` aparece por 4 s quando um vídeo retomado começa a tocar, e volta ao começo. *(Visto aparecendo em 2026-10-15; falta tocar nele.)*
- [ ] **Sem ANRs** (`StateFile`, 2026-10-18): playlist, posições, downloads e conversões em JSON fora da thread da interface. Conferir `dumpsys activity exit-info com.example.qtmediaplayer` depois de um dia de uso, e que a migração do QSettings não perdeu a playlist.
- [ ] **Miniaturas novas** (`ThumbService`, 2026-10-18): aparecem logo no formato certo, rolar uma pasta grande não trava, e na segunda abertura vêm do cache (`thumbs/v3/`). Pegam o quadro do começo do vídeo (100 ms). Miniatura de links pela `thumbnail` do yt-dlp (`imagefetch`, WebP pelo libwebp).
- [ ] **Posições com a hora** (2026-10-24, Tarefa 4): depois de atualizar, os vídeos retomam onde estavam (o `positions.json` antigo é lido e regravado no formato novo, sem `.bad` em `files/`). Não instalar por cima um APK de antes disso: ele poria o arquivo novo de lado.
- [ ] **Várias playlists** (2026-10-24, handoff de 2026-10-23, Tarefas 2 e 3): `PlaylistLibrary` com todas em `playlists.json` e as abas na gaveta da playlist (✕ fecha, + cria). Conferir: tocar um item de outra aba passa a tocar aquela playlist; próximo/anterior ficam nela; fechar a que toca para o player; o embaralhar vale para todas; renomear/apagar um arquivo que está em duas playlists. Conferir no celular que a atualização trouxe a playlist antiga inteira, com o item atual e as posições, e que `playlist.json` sumiu de `files/` só depois de `playlists.json` existir.
- [ ] **Playlist redesenhada** (2026-10-18, handoff "Player Redesign"): gaveta da direita, as três vistas (Masonry, Fileira dupla, Lista desde 2026-10-24: no máximo duas imagens lado a lado; segurar o botão de vista abre o menu delas), busca, ordenar (nome, duração, data, tamanho, tipo, pasta, Embaralhar, inverter), modo de repetição no cabeçalho, lixeira com confirmação, arrastar pela alça `≡` na vista Lista. Em retrato e em paisagem. Fechar a gaveta libera memória (`memory: released` no log).
- [ ] **Navegador de arquivos redesenhado** (2026-10-18): gaveta da esquerda, abas Arquivos / Downloads / Conversões, lugares em chips, pastas abrindo no lugar, + vira ✓, colar no cabeçalho. Na primeira vez "Acesso a todos os arquivos". **Lugar Termux** (seletor de pasta uma vez, depois direto; tocar um vídeo de lá).
- [ ] **Barra de controles** (2026-10-18): em pé, a barra de progresso na largura toda, transporte centrado (play no meio da tela), seis botões embaixo; deitado, uma linha só. Velocidade em lista, volume em barra vertical. Vídeo em pé com a barra inteira na tela (antes a última linha ficava cortada).
- [ ] Vídeo em pé não gira; em tela cheia continua em retrato. Vídeo em pé não entra em tela cheia sozinho, e sai dela se a tela cheia tinha sido automática.
- [ ] A tela não apaga enquanto um vídeo toca; pausado, volta a apagar normalmente.
- [ ] **Aba Info** (botão "i"): decodificador, quadros, codec, resolução, taxa de bits com unidade, tags, API gráfica. Abrir o mesmo vídeo normal e com `--es devArgs "--scratch --sw-decode <url>"`: o Decoder deve dizer "Hardware (MediaCodec c2.qti…)" no primeiro e "Software (FFmpeg)" no segundo; se o segundo disser hardware, tirar a condição `handleType()` de `MediaInfo::watchFrames()`.
- [ ] **Imagens**: uma foto (em pé conforme o EXIF), GIF e WebP animados, uma pasta com fotos, passar de imagem para vídeo com o gesto de lado. **Formatos novos** (2026-10-20, compilados no APK, nunca abertos): AVIF, SVG (animado também), BMP/TIFF/TGA/ICO…, **JPEG XL**, **RAW** de câmera (DNG, NEF, CR2…), **HEIC/HEIF** (pelo `ImageDecoder` do Android).
- [ ] **Pinça para zoom** (2026-10-18): dois dedos até 6×, um dedo move com zoom, toque duplo volta; foto nítida de perto (passando de 1,5×).
- [ ] **Abrir com** (2026-10-18): o app aparece no "Abrir com" de vídeos, áudios, imagens e links http(s); um arquivo da galeria ganha nome e pasta; abrir outro com o app já aberto.
- [ ] **Compartilhar** (2026-10-20): de um link do YouTube ou do navegador, "Download video" baixa e volta para o app de origem com um aviso; "Play video" toca.
- [ ] **Em segundo plano** (`background_running`, 2026-10-20): a música segue com a tela apagada ou em outro app; downloads e conversões avançam e terminam sem abrir o app; voltar ao app não trava.
- [ ] **Abrir uma gaveta pausa o vídeo** (2026-10-24): pelo ☰, pelo botão da playlist, puxando da borda e pelo `+` da playlist; música (só áudio) continua tocando; fechar não retoma.
- [ ] **Prévia de cenas** (segurar a miniatura de um vídeo, como no IBH): cenas de 10 em 10% a cada 0,2 s, com a barra e o tempo; soltar volta a miniatura; a segunda vez é instantânea. Na playlist e no navegador.
- [ ] **Prévia ao arrastar a barra de progresso:** bolha com o quadro e o tempo acima do dedo; o vídeo só pula ao soltar.
- [ ] **Janela de URL** cabendo na tela, com o teclado já aberto; Enter abre o link.
- [ ] **Tema**: `#121212`, sem preto puro nem em tela cheia; destaques cinza; item atual em branco; estilo Material nos menus e botões.
- [ ] **Downloads** (2026-10-16/17): HD com junção pelo FFmpeg, a notificação (pedido de permissão no Android 13+), o download seguindo com a tela apagada, retomar a fila depois de reabrir o app, "baixar o que está tocando", o yt-dlp atualizando no máximo uma vez por dia.
- [ ] **Menu de contexto** (2026-10-17): lixeira (atualização direta do `is_trashed` ou o diálogo do Android), abrir no Files (ColorOS), recortar/copiar/colar (também de e para o Termux), o menu da playlist com Baixar, e o copiar do Info. No build do Termux, a lixeira (`QFile::moveToTrash`) não moveu nem avisou: investigar com o log (`trash: … -> …`).
- [ ] **Toque** (2026-10-17): a vibração ao abrir o menu, o menu ao segurar o vídeo pausado (0,6 s), arrastar para o lado para buscar (e o deslize rápido ainda trocando de vídeo), puxar das bordas (faixa de 200 dp no meio, com a navegação por gestos), puxar de baixo, a inércia das listas.

## Depois

- [x] **Preview na barra de busca** (2026-10-16: `SeekPreview`; teste acima).
- [x] **`yt-dlp` embutido, fase 1: tocar links** (2026-10-16, `LinkResolver`). Testado no celular: 29,5 s para resolver, tocou.
- [x] **Baixar com o yt-dlp** (fase 2, 2026-10-16/17): aba Downloads, HD, serviço, lista salva (teste acima).
- [x] **Miniatura de links** (2026-10-18): a `thumbnail` do yt-dlp baixada pelo libcurl (`imagefetch`) e guardada pelo `ThumbService` (teste acima).
- [x] **Liberar os Firefox** (2026-10-17).
- [ ] **Aba Info para imagens:** com uma imagem aberta ela diz "Nothing playing"; mostrar nome, formato, resolução e tamanho (`MediaInfo` olha só o player).
- [ ] **Tocar numa imagem animada** (GIF/WebP) pausar e continuar a animação; hoje o toque só mostra os controles.
- [ ] **YouTube em HD:** hoje vem 360p (formato 18, o único com vídeo e áudio juntos). O FFmpeg próprio já tem DASH (libxml2), então um manifesto DASH local juntando vídeo e áudio pode funcionar agora; as outras opções são uma playlist HLS local ou o libmpv (sugestão do usuário).
- [ ] **Resolver mais rápido:** 29,5 s por link. Ver onde vai o tempo (Python subindo, YouTube, desafios de JavaScript no QuickJS) e se `--extractor-args` ou outro cliente do YouTube ajudam.
- [ ] **`fmt`** (vcpkg): linkado mas não usado. Usar ou tirar do `vcpkg.json`. (O `reflectcpp` já é usado: `StateFile`, `LinkResolver`, `ThumbService`.)
- [ ] **Queda silenciosa para software:** se o decodificador por hardware estiver ocupado na abertura (reinício logo depois de fechar o app à força), o FFmpeg decodifica por software sem avisar e o vídeo engasga. Ver se dá para detectar (pelo formato dos quadros, como a aba Info já faz em `MediaInfo`) e tentar de novo.
- [ ] **Licenças antes de publicar:** o LibRaw está linkado estaticamente (LGPL-2.1 ou CDDL-1.0), e o ícone usa o logo do Qt (marca registrada).
- [ ] **Prévias no build do Termux:** a prévia de cenas e a da barra de busca só existem no Android (`FrameGrabber`); no Termux:X11 a bolha mostra só o tempo.
- [ ] **GPU no build do Termux:** com VirGL o app aborta ("stack corruption detected"); hoje roda por software.
- [ ] **yt-dlp no build do Termux:** `pkg install yt-dlp` (o `yt-dlp-ejs` já está instalado).
- [ ] **Miniaturas de links `http`:** o Android bloqueia o download sem criptografia que o `MediaMetadataRetriever` faz (o FFmpeg toca normalmente). Liberar cleartext no manifest ou tirar a miniatura pelo FFmpeg.
- [ ] **Preview de QML** (`./buildApk.py --preview`): confirmar no Termux:X11 que salvar um `.qml` recarrega o app aberto.
- [ ] **Emacs e ranger do Termux** configurados para a pasta do projeto.
- [ ] **Ideias de 2026-10-16, não decididas:** desfoque de verdade atrás dos painéis (`MultiEffect`, medir na GPU), Kirigami (KF6; no APK teria de ser compilado com o NDK). (SQLite para a playlist saiu de cena: o `StateFile` em JSON resolveu os ANRs.)
