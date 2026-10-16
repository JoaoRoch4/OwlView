# TODO

Pendências do player, na ordem em que vão ser feitas. Marque `[x]` ao concluir e anote a data.

## Agora

- [ ] **Adicionar pasta à playlist.** *(Feito em 2026-10-15. Testado: escolher a Movies parecia não fazer nada, porque o Qt levava mais de 17 s para listar 100 vídeos, sem nenhum aviso, e o app foi fechado antes. Agora é uma consulta só ao Android; falta testar de novo.)* Um botão de pasta no painel da playlist abre o seletor de pastas do Android; os vídeos e áudios da pasta entram no fim da lista, em ordem de nome. A lógica (listar a pasta pelo URI `content://` da árvore, filtrar por tipo) fica em C++ no `PlaylistModel`/`PlayerSession`.
- [ ] **Tema preto e cinza-escuro.** *(Feito em 2026-10-15: `#121212`; falta ver no celular.)* Trocar o azul-marinho (`#09102B`) por preto/cinza-escuro, como nos prints do outro player, combinando com o painel translúcido. Vira o tema padrão (`Config.qml`).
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
- [ ] **Estilo Material**: menus, abas das configurações (linha verde que desliza), botões e barra de controles do mesmo tamanho de antes.
- [ ] **Barra de controles em pé** (2026-10-16, compilada e instalada pelo usuário): barra de progresso na largura toda com os tempos embaixo; uma linha com ☰, velocidade (lista), anterior, play, próximo, volume (barra vertical ao tocar), ⚙, tela cheia e playlist. Deitado, o layout de antes com barras mais grossas.
- [ ] **Prévia ao arrastar a barra de progresso:** bolha com o quadro e o tempo acima do dedo; o vídeo só pula ao soltar.
- [ ] **Janela de URL** cabendo na tela, com o teclado já aberto; Enter abre o link.
- [ ] **Vídeo em pé não entra em tela cheia sozinho**, e sai dela se a tela cheia tinha sido automática.
- [ ] Miniaturas pegando o quadro do começo do vídeo (100 ms, mudança do usuário).
- [ ] Depois dos testes: push dos commits para o `qtmobilemedia`.

## Depois

- [ ] **Preview na barra de busca:** ao arrastar a barra, mostrar uma miniatura do quadro naquele ponto, com o tempo, acima do dedo. Os quadros vêm do C++ (`MediaMetadataRetriever.getScaledFrameAtTime` numa thread, como as miniaturas da playlist, com cache por segundo arredondado); o QML só mostra.
- [ ] **`yt-dlp` embutido no app** (`youtubedl-android`): resolver e baixar links de páginas (YouTube etc.). O APK pode crescer, mas não pode ficar lento: o Python é extraído uma vez e os links são resolvidos em segundo plano.
- [ ] **Miniaturas de links `http`:** o Android bloqueia o download sem criptografia que o `MediaMetadataRetriever` faz (o FFmpeg toca normalmente). Liberar cleartext no manifest ou tirar a miniatura pelo FFmpeg.
- [ ] **Vídeos em pé:** a barra de controles é empurrada para baixo e a última linha fica cortada (problema conhecido, de antes do projeto).
- [ ] **Queda silenciosa para software:** se o decodificador por hardware estiver ocupado na abertura (reinício logo depois de fechar o app à força), o FFmpeg decodifica por software sem avisar e o vídeo engasga. Ver se dá para detectar (pelo log do MediaCodec ou pelo formato dos quadros, como a aba Info já faz em `MediaInfo`) e tentar de novo.
- [ ] **Emacs e ranger do Termux** configurados para a pasta do projeto.
