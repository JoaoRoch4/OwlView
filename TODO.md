# TODO

Pendências do player, na ordem em que vão ser feitas. Marque `[x]` ao concluir e anote a data.

## Agora

- [ ] **Adicionar pasta à playlist.** *(Feito em 2026-10-15, falta testar no celular.)* Um botão de pasta no painel da playlist abre o seletor de pastas do Android; os vídeos e áudios da pasta entram no fim da lista, em ordem de nome. A lógica (listar a pasta pelo URI `content://` da árvore, filtrar por tipo) fica em C++ no `PlaylistModel`/`PlayerSession`.
- [ ] **Tema preto e cinza-escuro.** *(Feito em 2026-10-15: `#121212`; falta ver no celular.)* Trocar o azul-marinho (`#09102B`) por preto/cinza-escuro, como nos prints do outro player, combinando com o painel translúcido. Vira o tema padrão (`Config.qml`).
- [ ] **Investigar a tela vermelha com Vulkan.** Com `QQuickWindow::setGraphicsApi(Vulkan)` a interface desenha, mas a área do vídeo fica vermelha (2026-10-14; ver "Known issues" no `CLAUDE.md`). Hipótese: os quadros do MediaCodec chegam como `AHardwareBuffer` e não passam para o Vulkan. Testar com decodificação por software e com os logs do RHI e do Qt Multimedia ligados.
  - *2026-10-15, pelo código-fonte do Qt Multimedia 6.12 (`ffmpeg/android/qffmpeghwaccel_mediacodec.cpp`):* com decodificação por hardware, cada quadro do MediaCodec chega por uma `SurfaceTexture` ligada a uma textura `ExternalOES` (`attachToGLContext`, `updateTexImage`), que só existe em OpenGL ES. No Vulkan não há contexto GL, a textura nunca recebe o quadro e sai lixo (vermelho). Não há caminho Vulkan (QTBUG-132174). Falta confirmar no aparelho: Vulkan com decodificação por software (`extraenvvars_QT_FFMPEG_DECODING_HW_DEVICE_TYPES` vazio na intent, o APK é debuggable) deve mostrar o vídeo.

## Testar no celular

A versão do commit `9e96df4` está instalada; só a rotação de vídeo deitado foi confirmada.

- [ ] A playlist volta ao reabrir o app, pausada na posição em que parou.
- [ ] O botão `<<` aparece por 4 s quando um vídeo retomado começa a tocar, e volta ao começo.
- [ ] Painel da playlist: visual em retrato e em paisagem, miniaturas, duração, arrastar pela alça `≡`.
- [ ] Vídeo em pé não gira; em tela cheia continua em retrato.
- [ ] Depois dos testes: push dos commits para o `qtmobilemedia`.

## Depois

- [ ] **`yt-dlp` embutido no app** (`youtubedl-android`): resolver e baixar links de páginas (YouTube etc.). O APK pode crescer, mas não pode ficar lento: o Python é extraído uma vez e os links são resolvidos em segundo plano.
- [ ] **Miniaturas de links `http`:** o Android bloqueia o download sem criptografia que o `MediaMetadataRetriever` faz (o FFmpeg toca normalmente). Liberar cleartext no manifest ou tirar a miniatura pelo FFmpeg.
- [ ] **Vídeos em pé:** a barra de controles é empurrada para baixo e a última linha fica cortada (problema conhecido, de antes do projeto).
- [ ] **Emacs e ranger do Termux** configurados para a pasta do projeto.
