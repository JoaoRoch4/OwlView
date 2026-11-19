# Fita de prévia da barra de progresso — design

2026-11-17. Conversa com o usuário nesta data; aprovação pendente. As lições do Image Board Helper vieram da sessão dele ("Port de TS"), que respondeu nesta data.

## A intenção

Ao arrastar a barra de progresso, a bolha acima do dedo mostra o quadro daquele ponto (`SeekPreview`, desde 2026-10). O usuário: **"em vídeos AV1 e online não aparece nada além do número da posição"**. Ele quer o que o Image Board Helper tem: uma **fita** de keyframes montada numa thread à parte, para que a cena apareça na hora, inclusive em vídeos online.

Por que falha hoje:

- **Online:** o `SeekPreview::request()` só começa quando `mediaKindOf(media::nameOf(source))` é vídeo. A URL que o yt-dlp devolve (`…/videoplayback?…` no YouTube) não tem extensão, e a prévia nem começa. Num link direto `.mp4` ela começa, mas cada posição do dedo vira um seek pela rede no `MediaMetadataRetriever`, e o cache (`Thumbnailer::seekFileFor`) fica preso a uma URL que expira.
- **AV1:** quem pega o quadro é o `MediaMetadataRetriever` do Android, e ele não devolve quadro desses vídeos no celular. O FFmpeg do próprio app tem o dav1d (`ports/ffmpeg`, "AV1 (dav1d) and VP9 (libvpx) in software").

## Objetivos

1. **A fita é montada quando o vídeo carrega** (escolha do usuário, 2026-11-17), em segundo plano, numa thread própria de prioridade baixa (`lowerThisThread()`). Quando ele arrastar, ela já está pronta.
2. **40 cenas** em `i/40` da duração (o `SEEK_STEPS` do IBH). Cada uma é o **keyframe antes do ponto, nunca depois**. Dois pontos no mesmo GOP viram uma cena só, e cada cena guarda o tempo real do seu keyframe.
3. **Cada cena aparece assim que fica pronta.** No IBH, esperar a fita inteira foi o defeito conhecido: o usuário soltava o dedo antes da primeira cena. A ordem é de grosso para fino (0, 20, 10, 30, 5, 15, 25, 35, …, em bit reverso), para que a fita fique espalhada por igual a cada momento, e também se a leitura parar no meio.
4. A bolha mostra **a cena mais próxima do dedo**, pelo tempo do keyframe, na hora.
5. **Com o dedo parado** (250 ms sem mover, o `kRestMs` do `PreviewRub`), o **quadro exato**: do keyframe anterior, decodifica adiante até o PTS do ponto. Ele toma o lugar da cena até o dedo mexer de novo. Mexer cancela a decodificação em curso. (No IBH esse quadro ficou adiado; aqui o libavcodec numa thread faz isso direto.)
6. **Funciona em tudo que o FFmpeg do app abre:** arquivo local, `content://`, link https direto (MP4, WebM pelos Cues, MKV) e o stream do yt-dlp (MP4 progressivo, HLS). AV1 pelo dav1d; H.264, HEVC e VP9 em software.
7. **Decodificação em software**, sem o `MediaCodec`: os decodificadores de hardware do SM6115 (no máximo uns 4 ao mesmo tempo, até 1920×1088) ficam com o vídeo que toca. O `borrowDecoder()` do `ThumbService` deixa de ser pedido pela barra.
8. **Cache em disco, para tudo:** a segunda vez é instantânea, inclusive depois de reabrir o app.
   - Num arquivo local ou `content://`, a chave é a URL da fonte.
   - Num link de página (YouTube…), a chave é `session.currentLink`, a página, e não o stream. Quem expira é a URL do stream, não os quadros, então a fita de um vídeo online sobrevive a um novo resolve e não gasta os dados de novo.
   - Num link direto, a chave é o próprio link.

## O que não entra

- **A prévia de segurar a miniatura** (`ScenePreview`, 10 cenas): continua no `MediaMetadataRetriever`. Usar a mesma fita ali (o que também resolveria o AV1 nas listas) é o passo seguinte, num pedido próprio.
- **O build do Termux e o PC Linux:** o FFmpeg só é linkado no Android (`vreduce_core`). Fora dele a bolha continua só com o tempo, como hoje (TODO "Prévias no build do Termux").
- **Uma opção nas Settings** (só no Wi-Fi, desligar). O usuário escolheu montar sempre ao carregar, ciente dos dados. Fica para depois, se ele pedir.
- **Referer e cabeçalhos:** a fita abre a URL como o player abre, sem cabeçalhos. Se um dia o player passar um Referer (o host rápido do rule34 dá 403 sem ele), a fita passa o mesmo.
- **O buffer maior dos vídeos online, com animação de carregamento:** pedido na mesma conversa, é outro projeto, com design próprio depois deste.

## Antiobjetivos (o que seria um fracasso mesmo funcionando)

- Travar ou engasgar o vídeo que toca: a fita roda com nice 10 e decodifica um quadro por vez.
- **Disco na thread da GUI** (a regra dos ANRs de 2026-10-18): toda operação de disco roda na thread da fita, nunca durante a abertura do app. Isso vale para gravar cada JPEG e o JSON, apagar o quadro exato anterior e varrer o cache.
- Baixar o vídeo inteiro online:
  - Um servidor sem Range (o AVIO não consegue buscar, `!(pb->seekable & AVIO_SEEKABLE_NORMAL)`) abandona a fita na hora.
  - **Na rede (http(s) e HLS)**, a leitura de cada fita tem um **teto de 12 MB** (o `REEL_MAX_BYTES` do IBH). A ordem de grosso para fino faz com que o corte deixe uma fita mais rala, mas espalhada.
  - O quadro exato tem um **teto próprio de 4 MB por pedido**, porque online ele baixa o GOP inteiro a cada repouso. Passou disso, fica a cena.
  - Em arquivo local não há teto: ler é de graça, e o cache faz a CPU ser gasta uma vez só.
- Encher a memória: os quadros vão para JPEG em disco, nunca 40 imagens RGBA na RAM (40 × 512×288×4 = 23 MB por fita).

## Abordagens consideradas

1. **Escolhida: o FFmpeg do app (libavformat + libavcodec + swscale) numa thread.** O libavformat lê o índice uma vez (o `moov` do MP4, onde estiver no arquivo, ou os Cues do WebM). A cada cena, `av_seek_frame(…, AVSEEK_FLAG_BACKWARD)` e o primeiro pacote de vídeo, que é o keyframe. No http, o protocolo do FFmpeg pede só aquele trecho por Range. É o que o `buildReel` do IBH faz à mão, só que vale para todo formato e pode ser cancelado (`AVIOInterruptCB`).
2. **Manter o `MediaMetadataRetriever` e só montar a fita antes:** continua sem AV1 (o problema relatado), não pode ser cancelado no meio de uma chamada, faz um seek pela rede a cada quadro e só existe no Android.
3. **Portar o leitor de MP4 do IBH (`src/video/mp4.ts`) com Range pelo curl:** só serve para MP4. WebM, MKV e HLS ficariam de fora, e refaz o que o libavformat já faz.

## O desenho

### C++

- **`SeekPreview`** (o mesmo tipo QML, `src/seekpreview.{h,cpp}`) passa a ser a fita. O QML continua lendo `frame` (uma URL de arquivo JPEG) e chamando `request(ms)`/`clear()`. Mudanças:
  - **Nova propriedade `video` (bool)**, que o `Main.qml` liga a `mediaPlayer.hasVideo`. Com `source` e `video == true`, a fita começa a ser montada. O teste de `mediaKindOf()` sai: é ele que barra o online.
  - **A fonte some ou muda:** a montagem em curso para (a geração sobe e o callback de interrupção do AVIO devolve 1).
  - **`request(ms)`:** escolhe, entre as cenas prontas, a de keyframe mais próximo de `ms` e publica `frame`. Também reinicia o timer de 250 ms do quadro exato.
  - **Timer de repouso:** pede à thread o quadro exato de `ms`. Quando ele chega, `frame` passa a ser esse arquivo, se o dedo ainda está ali.
  - **`clear()`:** cancela o quadro exato em curso. A fita continua montando.
- **Interface `ReelReader`** (`src/reelreader.h`), a costura entre a lógica e o FFmpeg, para os testes:
  - `open(QUrl)` → duração em ms, ou falha.
  - `keyframeAtOrBefore(ms)` → o tempo do keyframe e a imagem dele, já girada e escalada.
  - `exactFrame(ms)`.
  - `bytesRead()`.
  - O cancelamento, por um `std::stop_token` como no `vreduce::Input`.
- **`FfmpegReelReader`** (`src/ffmpegreelreader.{h,cpp}`, só no Android, no bloco `if(ANDROID)` do `CMakeLists.txt`, linkado ao `AppFFmpeg::*`):
  - **Abertura:** local e `content://` por um `Reader` sobre `QFile`, como o motor de redução faz (`src/reduce/input.cpp`); https pela URL direto, com `multiple_requests=1` (keep-alive entre os Ranges), `reconnect=1` e um `rw_timeout`.
  - **Leitura:** `avformat_find_stream_info` com `probesize` e `analyzeduration` baixos.
  - **Decodificador:** sempre em software e escolhido por nome quando pode haver mais de um.
    - Para AV1, `avcodec_find_decoder_by_name("libdav1d")`. O `avcodec_find_decoder(AV_CODEC_ID_AV1)` pode devolver o `av1` nativo (que só funciona com hwaccel) ou o `av1_mediacodec`, conforme a ordem de registro, e é justamente o caso do bug.
    - Em nenhum codec usar um decodificador com `AV_CODEC_CAP_HARDWARE` ou de nome terminado em `_mediacodec`.
    - Uma thread de decodificação.
    - O log de cada fita diz o `codec->name`.
  - **Imagem:** a rotação da matriz de exibição e o SAR aplicados, e o `sws_scale` para 512 px de largura (o tamanho do `SeekPreview` de hoje, o dobro da bolha de 256 dp).
  - **Reaproveitar:** os wrappers RAII de `src/reduce/av.hpp`.
- **Fora do Android:** um `ReelReader` que nunca abre nada (a bolha fica só com o tempo, como hoje no Termux).
- **Nova propriedade `key` (QUrl)**, que o `Main.qml` liga a `session.currentLink`. Vazia, a chave do cache é o `source`.
- **Disco:**
  - As fitas: `CacheLocation/reels/v1/<sha1 da chave>-<i>.jpg`, mais um `<sha1>.json` com os tempos das cenas, reescrito a cada cena nova (uma fita interrompida continua de onde parou).
  - **Limite do cache:** passou de 64 MB, as fitas mais antigas saem até 48 MB. É a regra do `ThumbService` (`kPagesMaxBytes`/`kPagesKeepBytes`, 256→192 MB), numa escala menor: uma fita ocupa uns 40 × 30 KB, então 64 MB guardam umas 50 fitas. A varredura roda na thread da fita, antes da primeira fita depois de o app abrir.
  - Quadro exato: `CacheLocation/reels/exact-<n>.jpg`, com o anterior apagado. O nome muda a cada vez para o `Image` do QML não reaproveitar o cache dele.
  - O `Thumbnailer::seekFileFor` e os arquivos `-t<s>-512.jpg` deixam de ser usados. Os que já existem saem na varredura do `ThumbService`, se ele os pegar, ou ficam (são poucos).
- **Lógica sem FFmpeg** (testável na nuvem, dentro do `SeekPreview` ou num `SeekReel` puro):
  - a ordem de grosso para fino;
  - a deduplicação por tempo de keyframe;
  - a cena mais próxima;
  - o teto de bytes (só na rede);
  - a geração e o cancelamento.

### QML

- `Main.qml`: `SeekPreview { source: mediaPlayer.source; key: session.currentLink; video: mediaPlayer.hasVideo }`.
- `PlaybackSeekControl.qml`: nada muda no contrato (`previewFrame`, `previewRequested`, `previewEnded`). A bolha já mostra o `Image` quando há um quadro e o tempo sempre.

### Testes (a regra de 2026-11-15: pela tela também, na nuvem)

- **`tst_seekreel`** (C++, com um `ReelReader` falso que responde tempos de keyframe, atrasos e falhas):
  - a ordem de grosso para fino;
  - a deduplicação;
  - a cena mais próxima;
  - o teto de 12 MB, que corta a fita e a deixa espalhada;
  - uma fonte nova cancela a anterior;
  - sem vídeo e ao vivo (duração desconhecida), nada;
  - a segunda abertura sai do disco, sem o leitor, também quando o `source` muda e a `key` (a página) é a mesma;
  - o limite de 64 MB tira as fitas mais antigas;
  - o teto de 12 MB vale na rede e não num arquivo local;
  - repouso de 250 ms dá o quadro exato, e mexer antes cancela.
- **`tst_ffmpegreelreader`** (o leitor de verdade, porque o FFmpeg não é Android nem hardware, e os dois bugs relatados precisam rodar na nuvem):
  - Compila o `FfmpegReelReader` contra o FFmpeg do runner (`ubuntu-24.04`: apt `libavformat-dev libavcodec-dev libswscale-dev libavutil-dev`, FFmpeg 6.1, com `libdav1d`).
  - O código usa só API que existe no 6.1 e no 9.x do app. Por exemplo, `codecpar->coded_side_data` com `av_packet_side_data_get` para a matriz de exibição, e não `av_stream_get_side_data`, que sumiu. O `tests/CMakeLists.txt` acha o FFmpeg por `pkg-config`, e o `tests.yml` instala esses pacotes.
  - Fixtures pequenos commitados em `tests/data/` (uns poucos segundos, poucos KB):
    - um H.264 MP4 com o `moov` no **fim**;
    - um AV1 (WebM ou MP4);
    - um com a matriz de rotação de 90°.
  - Um servidor HTTP mínimo dentro do teste (`QTcpServer`, que responde `206` com `Content-Range` quando pedem Range) serve o fixture num caminho **sem extensão** (`/videoplayback?id=1`), como a URL do yt-dlp.
  - O teste confere:
    - as cenas saem nos tempos certos dos keyframes, no arquivo local e pelo http;
    - o AV1 decodifica, e o decodificador escolhido é o `libdav1d`;
    - o quadro girado sai em pé;
    - um servidor que responde `200` sem Range faz o leitor desistir, sem ler o arquivo inteiro;
    - o teto de bytes conta o que passou pelo http.
- **`tst_ui_seekbar`** (UiHarness):
  - carrega o `PlaybackSeekControl` com um `SeekPreview` cujo leitor é o falso;
  - arrasta a barra com `press`/`slide` e confere que o `Image` da bolha mostra a cena mais próxima;
  - para o dedo e confere que ele passa ao quadro exato;
  - solta e confere que a bolha some.

## Decisões minhas (sem o usuário), para conferir

- **Uma thread e um leitor por `SeekPreview`:** a fita e o quadro exato dividem o mesmo `AVFormatContext`. Entre uma cena e a próxima, a thread olha se há um quadro exato pedido e o atende primeiro. Um pedido espera no máximo uma cena.
- **A chave do cache** é a URL da fonte (ou a página) mais o tamanho do arquivo, quando se sabe. Assim um arquivo trocado no mesmo caminho não mostra a fita velha.
- **As fitas online ficam em disco como as locais**, pela página, em vez de numa pasta apagada a cada abertura: o vídeo revisto não gasta os dados de novo.
- **O limite do cache** é 64→48 MB, os mais antigos primeiro, a mesma regra do `ThumbService` numa escala menor.
- **O quadro exato tem teto de 4 MB por pedido** na rede.
- **No HLS**, os bytes lidos se contam pelos AVIO de cada segmento (o `io_open`/`io_close2` do `AVFormatContext`), não só pelo `pb` de fora, para o teto de 12 MB valer ali também.
- **A montagem começa assim que `video` vira true**, sem atraso extra: o nice 10 já deixa a CPU para o player e a GUI.

## O que fica com quem implementar

- Como deixar o `PlaybackSeekControl` arrastável no teste: o slider tem `enabled: root.mediaPlayer.seekable`, então uma duração sozinha não basta. As saídas são um `MediaPlayer` de verdade com um fixture de `tests/data` carregado (seekable, com duração), ou separar `seekable` e `duration` do `mediaPlayer` em propriedades do controle.
- Os valores de `probesize`/`analyzeduration`/`rw_timeout`, e `skip_loop_filter` (que acelera o H.264/HEVC, com perda quase invisível a 512 px).
- Se o `FfmpegReelReader` usa direto o `vreduce::Input` (que hoje só aceita um `Reader`) ou um `AVFormatContext` próprio.
- Usar `avformat_index_get_entry` (MP4) para saber de antemão o keyframe de cada cena e pular o seek das cenas repetidas.
- O log de cada fita (`qInfo`, como o IBH): resolução, codec, cenas, KB lidos, ms. O usuário mede pelo `./buildApk.py --log`.
