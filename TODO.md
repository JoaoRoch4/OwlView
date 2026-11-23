# TODO

Pendências do player, na ordem em que vão ser feitas. Marque `[x]` ao concluir e anote a data. Atualizado em 2026-11-23: o que já foi feito foi para o `done.md`, inclusive os recursos que faltam conferir no celular (seção "Testar no celular" de lá).

## Agora

- [ ] **Durações na grade de uma pasta e na busca da Home** (do item "Tela inicial", 2026-10-24): elas não pedem as durações ao `ThumbService` (`want()`) nem se refazem quando chegam, então um arquivo que nenhuma gaveta sondou mostra "MP4" no lugar da duração, e um vídeo em pé sai cortado em vez de com faixas laterais.
- [ ] **A lixeira no build do Termux** (do item "Menu de contexto", 2026-10-17): o `QFile::moveToTrash` não moveu nem avisou. Investigar com o log (`trash: … -> …`).
- [ ] **"Slide ou play" como opção nas Settings** (pedido do usuário de 2026-10-24, ainda aberto).
- [ ] **Regras provisórias da tela inicial** (2026-10-24, Tarefa 6, `HomeFeed`; o PROMPT do handoff pede regra simples onde falta dado): "continuar assistindo" são as 20 posições anotadas por último; "recomendados" são arquivos sem posição das pastas do que se está vendo (os seguintes pelo nome, como episódios) e depois os mais novos; pasta "nova" é a que tem arquivo dos últimos 7 dias sem posição (o app não sabe o que já foi visto até o fim: a posição some nos últimos 5 s). Rever quando houver um histórico de reprodução de verdade.
- [ ] **Miniaturas pela GPU** (2026-10-24, o usuário: "medir primeiro, mas depois"): comparar, num vídeo real no celular, o `MediaMetadataRetriever` de hoje (já decodifica no hardware; a CPU faz a conversão de cor, a cópia do `Bitmap` e o WebP) com um player escondido + `QVideoSink` + `QVideoFrame::toImage()` na GPU com o vídeo principal pausado; trocar só se ganhar em tempo e memória.
- [ ] **Auditoria de C++ moderno** (pedida em 2026-10-24, cortada pelo limite de uso): onde `enum class`, `std::variant` com `std::visit`, `constexpr` e templates simplificam ou aceleram `src/` (por exemplo o ler/validar/gravar JSON repetido em volta do `StateFile`, os quatro plugins de imagem, os auxiliares de JNI). Sem quebrar o que o QML lê (`Q_ENUM` com maiúscula e os números já salvos).
- [ ] **Revisão do código das mudanças de 2026-10-16 em diante** (navegador, imagens, prévias, layouts; e as grandes de 2026-10-18 a 20: `ThumbService`, `StateFile`, redesenho, redução, plugins de imagem): a revisão por agentes não rodou (limite de sessão). Pontos a olhar: threads e JNI do `ScenePreview`/`SeekPreview`/`FrameGrabber`/`ThumbService`, a regra C++/QML nos QML novos, os plugins de imagem com arquivos ruins.

- [ ] **Trocar o yt-dlp pelo NewPipeExtractor + FFmpeg próprio** (pedido em 2026-10-24: "colocar o mpv no app para download e streaming e tirar ytdl"; decidido no mesmo dia, depois de ver as opções). O mpv **não** entra: ele mesmo depende do yt-dlp (`ytdl_hook`) para links do YouTube e, no Android, pela render API só tem `mediacodec-copy` (perde o zero-copy de hoje); o vcpkg **não muda**. Decisões do usuário: caminho (b) e só os sites do NewPipe bastam (YouTube, SoundCloud, PeerTube, Bandcamp, media.ccc; o resto do yt-dlp sai).
  - **Extrator:** NewPipeExtractor (Java, sem Python; v0.26.5 de 2026-08-15, pelo JitPack `com.github.TeamNewPipe:NewPipeExtractor`) no `android/build.gradle`, com um `Downloader` em Java sobre `HttpURLConnection`, chamado do `LinkResolver` por JNI numa thread. Devolve título, duração, miniatura e as streams separadas de vídeo e de áudio (e as juntas, 360p). GPL-3: tudo bem enquanto o app não for publicado.
  - **Streaming HD:** o FFmpeg próprio já tem o demuxer DASH (libxml2). Gerar o MPD com os `YoutubeProgressiveDashManifestCreator`/`YoutubeOtfDashManifestCreator` do próprio NewPipe e tocar pelo Qt Multimedia. Conferir antes: um MPD local aberto pelo Qt cai em "Protocol 'https' not on whitelist" do FFmpeg; se cair, servir o MPD por um servidor HTTP local (`127.0.0.1`) para os segmentos herdarem o https.
  - **Downloads:** baixar vídeo e áudio com a libcurl (já no vcpkg) e remuxar em MP4 com a `libavformat` do FFmpeg próprio, em C++, com o progresso das duas partes; sem o AAR do ffmpeg do youtubedl-android.
  - **Sai:** youtubedl-android (library e ffmpeg, uns 60 MB no APK), `src/ytdlp.{h,cpp}`, `YtDlpLines.java`, as datas de atualização do yt-dlp em QSettings; rever o `QT_ANDROID_LEGACY_PACKAGING`, que existe por causa do `libpython.so`. O build do Termux fica sem links (não há NewPipe sem Java).
  - **Testes de host:** a escolha das streams (qualidade da aba Downloads: 1080p/720p/480p/áudio, H.264+AAC primeiro) e o remux, em C++ puro.

## Em aberto (decisões do usuário)

- [ ] **PR #2 (draft)** `claude/confident-mayer-f6bbsc`: build para Linux desktop (preset `linux`). Testado só num container de nuvem; falta no PC do usuário e conferir que o preset `android` ainda configura no Termux. Decidir o destino dele.
- [ ] **PC novo, fase A** (`docs/superpowers/plans/2026-10-20-pc-workflow-fase-a.md`, 12 tarefas; design em `docs/superpowers/specs/2026-10-19-pc-workflow-design.md`): design aprovado em 2026-10-20, **o plano ainda não**. Nenhuma tarefa começou. Não começar sem a aprovação.

## Testar no celular

Os recursos feitos que faltam conferir estão no `done.md`, seção "Testar no celular".

- [ ] **Se o `./buildApk.py -g` recusar o APK da nuvem** (anotado em 2026-11-20, a pedido do usuário): desde `68ba42a` um achado do qmllint deixa o Build APK vermelho, e o `--cloud` só aceita uma execução verde, mesmo com o APK compilado. Olhe primeiro o passo "qmllint" da execução (`gh run view <id> --log | grep "to fix"`): a divisão do `Main.qml` em `UiMain.qml` e componentes pode deixar alguns achados no começo. O X11 também pode falhar por um erro de execução do QML (`.github/x11/run.sh`, o log do app no artifact `x11-shots`).

## Depois

- [ ] **Qt 6.12.1 no celular** (o usuário, 2026-11-23: "coloca no todo, usa 6.12 no termux mesmo"). Hoje o celular compila com o 6.12.0 do começo ao fim, e a nuvem com o 6.12.1. O host e o alvo precisam ser a mesma versão: o `qmlcachegen` 6.12.0 do Termux com o alvo 6.12.1 quebrou o build `-x` (veja o `CLAUDE.md`, Configuração do build).
  - **O caminho simples:** esperar o pacote 6.12.1 do Termux (`apt-cache policy qt6-qtbase`, ou o `TERMUX_PKG_VERSION` de `x11-packages/qt6-qtbase/build.sh` no termux-packages, que estava em 6.12.0 em 2026-11-23). Quando chegar, atualize todos os `qt6-*` juntos. Depois troque o caminho no preset `android` para `~/Qt/6.12.1/android_arm64_v8a`, sem desligar a checagem de versão, e reconfigure com `-c`. O 6.12.1 de Android já está instalado lá.
  - **Compilar à mão (começado e parado em 2026-11-23):**
    - o que existe em `~/qt-host-6.12.1/` do container:
      - os fontes 6.12.1 do `qtbase`, do `qtdeclarative` e do `qttools`, que vieram do repositório online pelo `aqt install-src linux_arm64 6.12.1` (o `download.qt.io` e as tags do GitHub não têm o 6.12.1);
      - as receitas e os patches do Termux em `recipes/`;
      - o `build.sh`, que instala em `~/Qt/6.12.1/termux_arm64` do Termux, nunca no `$PREFIX`, e compila pelo ccache com `-j 3`.
    - Os patches do qtbase já estão aplicados. O do `src/gui/CMakeLists.txt` foi aplicado à mão, porque a linha mudou no 6.12.1.
    - O configure precisa de `-DCMAKE_CROSSCOMPILING=OFF`, que o script já passa. Sem ele, o CMake trata o `CMAKE_SYSTEM_NAME=Linux` dentro do Termux como build cruzado e pede `QT_HOST_PATH`.
    - Falta compilar os três módulos (horas, com o celular quente). Depois apontar `QT_HOST_PATH` e `QT_HOST_PATH_CMAKE_DIR` do preset para esse prefixo e conferir com o `-x`, que tem de passar o `Config_Config_qml.cpp`.

- [ ] **Home, pedidos de 2026-11-18** (o usuário, pelos prints das 08:15 a 08:22; para depois):
  - **Ver tudo:** "Continue watching", "Recently added" e "Recommended" do For you ganham uma seta que abre a seção na tela inteira.
  - **"Continue watching" vira playlist** (uma playlist de verdade, ou um "salvar como playlist": decidir com o usuário).
  - **Folders:** abrir a pasta no gerenciador de arquivos do Android (um `ACTION_VIEW` de pasta, ou o `DocumentsContract` no app Arquivos).

- [ ] **Uma janela para ver os posts pelo app** (o usuário, 2026-11-18, "no futuro"): navegar pelos posts dos boorus do Image Board Helper (rule34, gelbooru, safebooru, xbooru) dentro do app, sem o Firefox. Liga com as etapas já pedidas: as tags no SQLite (`MediaDb`: as tabelas `tags` e `media_tags` já existem, presas ao id do arquivo) e o gallery-dl, ou a reescrita dele em C++, que dá as tags de cada post em JSON. Decidir com o usuário quando começar:
  - **De onde vêm os posts:** a API dos sites (o rule34 pede a chave do usuário; o script já a usa, `apiKey`/`r34Api` em `thumbs/marks.ts` do IBH) ou o gallery-dl.
  - **O login:** favoritos e votos pedem a conta do site; o app não tem os cookies do Firefox.
  - **O que a janela faz:** lista em grade (a `TileView`/`HomeMasonry` servem), abrir o post no player, baixar (o `DownloadManager`, já com libcurl para imagens), favoritar.
  - **Como conversa com o script:** o servidor (`ScriptBridge`) hoje só recebe downloads; um "abrir no app" a partir de uma busca do script seria uma rota nova no contrato (`types/qtmediaplayer.d.ts` do IBH, os dois repositórios juntos).

- [ ] **A chave da API do rule34 no app** (o usuário, 2026-11-18, "depois"; o primeiro passo da janela de posts acima). Como o script faz (`src/thumbs/marks.ts` do IBH), para o app fazer igual:
  - **A chave:** o usuário cola o que a página de opções da conta do rule34 mostra; vale o texto que tem `api_key=<32+ hex>` e `user_id=<n>`, guardado como `&api_key=…&user_id=…` (`parseApiKey`); outro texto é recusado com aviso, vazio apaga. O painel mostra "definida (user N)", nunca a chave.
  - **Os pedidos:** `GET https://api.rule34.xxx/index.php?page=dapi&s=post&q=index&json=1` + a consulta (`&id=…`, `&tags=…&pid=…&limit=…`) + a chave. Uma recusa vem em texto puro (`authentication`, `api_key`, `access denied`), não JSON: a chave fica marcada como recusada até ser trocada, sem repetir pedidos. No app, pelo libcurl (`FileFetch`/`curlcerts`), fora da thread da interface.
  - **Onde guardar:** como o token do servidor, no `Preferences` (QSettings), em Configurações → Image Board Helper, com o mesmo campo de senha; nunca em log.
  - **Um teste por regra que existe nos dois lados** (a regra do CLAUDE.md do IBH): os mesmos textos colados aceitos e recusados no `parseApiKey` do script e no do app.

- [ ] **Avisos por voz e notificação** (pedido em 2026-10-25, depois do aviso de adb caído, `warn_no_adb()`, que o usuário aprovou: notificação própria, vibração e a voz do `termux-tts-speak`): "compilação concluída" e "a compilação falhou" no fim de cada build do `buildApk` (no `runner`, com o tempo que levou); e, no Claude Code, "Claude está perguntando" (quando abro uma pergunta, `AskUserQuestion`) e "Claude está livre" (quando termino e fico esperando): hooks no `~/.claude/settings.json` (`Notification`, `Stop`, `PreToolUse` do `AskUserQuestion`), chamando o `termux-tts-speak` e o `termux-notification` pelo `native`, com ids próprios, para uma não substituir a outra.
- [ ] **Mini player flutuante** (pedido em 2026-11-14; é a "janela flutuante depois" do comentário do `background_running` no manifest): o vídeo continua numa janelinha por cima dos outros apps ao sair do app tocando. Caminho no Android: picture-in-picture (`android:supportsPictureInPicture="true"` na `PlayerActivity`, `PictureInPictureParams` com a proporção do vídeo, `setAutoEnterEnabled(true)` para entrar sozinho ao ir para a tela inicial, e `setActions` com tocar/pausar e próximo como `RemoteAction`), e no QML o layout de PiP: só o vídeo, sem barras nem gavetas (`onPictureInPictureModeChanged` → C++ → QML). Conferir que o quadro do MediaCodec (textura `ExternalOES` no OpenGL ES) continua chegando na janelinha e que o `PlaybackService` e a notificação de mídia convivem com ela. **Os dois** (decidido pelo usuário em 2026-11-14): além do PiP do sistema, um **mini player dentro do app**, o vídeo encolhido num canto (arrastável, tocar volta à tela cheia, um X fecha) enquanto se navega pelas gavetas e pela tela inicial, em vez de pausar o vídeo ou deixá-lo atrás delas. **Como no YouTube** (o usuário, 2026-11-14): tocar num vídeo novo com o mini player aberto fecha o mini player e abre o vídeo novo na janela de vídeo normal, em tela cheia; o mini player não vira uma segunda fila nem continua tocando o anterior. No QML: o mesmo `VideoOutput` (o app tem um só `MediaPlayer`) reposicionado e redimensionado, não um segundo player, para não abrir outro decodificador de hardware; as gavetas hoje pausam o vídeo ao abrir (por causa da prévia ao segurar, que precisa do decodificador): rever essa regra com o mini player aberto.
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
