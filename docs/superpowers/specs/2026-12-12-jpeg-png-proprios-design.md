# JPEG e PNG pelas bibliotecas do vcpkg (desenho curto)

O usuário, 2026-12-12: "Eu queria decodificar as imagens pelo libjpeg-turbo e
lib png por o do qt é muito lento"; depois, "É o libjpeg-turbo, pode seguir".

## Intenção

Abrir fotos mais rápido: a foto no player e as miniaturas da Home. Hoje os dois
passam pelo leitor de imagens do Qt (o `Image` do `VideoStage.qml`, com o
`sourceSize` da tela, e o `QImageReader` do `ThumbService`), e o Qt para
Android traz cópias próprias do libjpeg-turbo e do libpng, que (a medir)
compilam sem o NEON do processador.

- **Objetivo:** JPEG e PNG decodificados pelo libjpeg-turbo 3.2 (NEON,
  `WITH_SIMD=ON` no port) e pelo libpng 1.6.59 do vcpkg, em todo lugar do app
  que lê imagens pelo Qt, sem mexer no QML.
- **Não-objetivo:** JPEG 2000; escrever JPEG ou PNG (só a leitura); trocar o
  zlib.
- **Anti-objetivo:** uma foto que abre torta (a rotação do EXIF perdida), com
  cores erradas, ou mais lenta que hoje.

## Abordagens

1. **Plugins de formato próprios (a escolhida).** Um `JpegHandler` e um
   `PngHandler` em `src/media/formats/`, no molde do `JxlHandler` e do
   `AvifHandler` (um `QImageIOPlugin` estático, `Q_IMPORT_PLUGIN` no
   `main.cpp`). O Qt escolhe o plugin de um formato pela chave, e um plugin
   estático do app entra antes dos dinâmicos do Qt: a foto do player e as
   miniaturas passam a usá-los sem nenhuma mudança no QML.
2. **Um provedor de imagens próprio** (`image://photo/`): o QML trocaria a
   fonte das fotos; as miniaturas e todo outro leitor continuariam no Qt.
   Mais mudança, menos alcance.
3. **Recompilar o Qt com o libjpeg do sistema:** o Qt do Android vem pronto
   (o instalador da Qt e o `install-qt-action`); fora de alcance.

## O que fica decidido

- **JPEG:** o `scaledSize` do leitor vira a escala do DCT do libjpeg-turbo
  (1/2, 1/4, 1/8: a menor que ainda cobre o tamanho pedido) e o resto da
  redução é o `QImage::scaled` suave, como o `qjpeg` faz. A orientação do EXIF
  responde por `ImageTransformation` (o `autoTransform: true` do `Image` e o
  `setAutoTransform` do `ThumbService` a aplicam). Perfil de cor ICC: o
  `QColorSpace` da imagem, quando houver. CMYK e escala de cinza saem como o
  `qjpeg` os entrega.
- **PNG:** libpng com as transformações para 8 bits por canal (16 bits viram
  8, paleta e cinza viram RGB/ARGB, `tRNS` vira alfa), saída
  `QImage::Format_ARGB32` ou `RGB32`; o gama e o perfil ICC como o `qpng`;
  PNG animado (APNG) fica com o Qt (o plugin recusa: só a primeira imagem).
- **Medir antes e depois:** um teste de desempenho no Qt Test decodifica uma
  foto de câmera de 12 MP (JPEG) e um PNG grande pelo Qt e pelos plugins novos,
  no tamanho da tela, e registra os tempos. Na nuvem é x86_64 (o SIMD de lá),
  não o celular: os números do celular vêm do log do app (uma linha com o
  tempo de cada decodificação de foto). Se o ganho não aparecer, os números
  vêm ao usuário antes de seguir.
- **Testes:** o resultado dos plugins igual ao do Qt (as dimensões, a
  orientação, os pixels dentro de uma tolerância pequena) em fotos geradas
  nos testes: as oito orientações do EXIF, cinza, CMYK, PNG com paleta, com
  `tRNS`, 16 bits e entrelaçado; e um teste de tela que abre a foto no
  `VideoStage` e confere que o plugin novo foi quem a leu.

## Para o construtor

A ordem dos plugins quando dois têm a mesma chave (conferir na documentação do
Qt 6.12 e num teste: o `QImageReader` precisa escolher o do app), o nome das
chaves (`jpeg`, `jpg`, `png`), e se o libpng do Android sai com NEON (o
símbolo `png_init_filter_functions_neon` na biblioteca).
