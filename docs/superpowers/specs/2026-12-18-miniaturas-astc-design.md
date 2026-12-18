# Miniaturas em textura comprimida (ASTC 4×4) e na resolução nativa

## Pedido

- "Continua trabalhando na compressão binária de texturas e a decodificação em resolução nativa, para que o armazenamento seja pouco, mas ela exibe na melhor qualidade possível." (o usuário, 2026-12-18)
- O formato da GPU já estava escolhido: ASTC 4×4 ("escolhe um formato parecido com bc7 mas que seja melhor pra adreno", 2026-12-15).
- O formato do disco: "UASTC + zstd" (a pergunta de 2026-12-18).
- "Esse vai ser o primeiro uso prático do VKG. Então, se você precisar modificar, modifica." (2026-12-18)

## Por quê

- Hoje cada miniatura vai à GPU descomprimida, em RGBA: 1,6 MB numa página de 640×640. Com 30 na tela, são ~48 MB de textura.
- No disco, são três arquivos por mídia (128, 256 e 640), em WebP ou BMP. O BMP de 640 tem 1,2 MB.
- A página maior tem 640 px. Num quadro mais largo que isso (o mosaico em paisagem, duas colunas de ~800 px), a imagem é esticada e fica borrada.
- O que se quer: pouco espaço, no disco e na memória da GPU, e cada miniatura mostrada nos pixels que o quadro tem, sem esticar.

## Objetivos

1. **Na GPU, ASTC 4×4:** 8 bits por pixel, 4 vezes menos que o RGBA. É o formato que a Adreno 610 lê direto (`GL_KHR_texture_compression_astc_ldr`), com a qualidade mais perto do BC7.
2. **No disco, KTX2 com UASTC, RDO e zstd:** ~2–3 bits por pixel. Ao carregar, o UASTC vira ASTC 4×4 por transcodificação (uma tabela por bloco, sem recomprimir), quase sem perda.
3. **Resolução nativa:** a página é feita no tamanho que o quadro ocupa em pixels do aparelho, com a pirâmide de mipmaps no mesmo arquivo. Um quadro menor usa o nível da pirâmide logo acima do tamanho dele, e só esse nível e os menores vão para a GPU.
4. **O `vkg` (`owl::gl`) faz o envio.** É o primeiro uso real dele, e ele cresce para isso: textura comprimida, com mipmaps.

## Fora do escopo

- Os blocos do visualizador de imagens em ASTC: o módulo da stl serve a eles depois, sem mudar o desenho.
- As miniaturas de vídeo pela GPU (MediaCodec → FBO): continuam pelo caminho de hoje até virarem pixels, e daí seguem o mesmo caminho de uma imagem.
- O ETC1S (o Basis menor): no disco ele seria menor, mas a qualidade é pior, e o pedido é a melhor possível.

## O que não pode acontecer (anti-objetivos)

- A rolagem ficar mais pesada do que hoje. Codificar o UASTC é lento, então nunca acontece no caminho de mostrar (ver "O primeiro pedido").
- Uma miniatura sumir onde a GPU não tem ASTC (o X11 da nuvem, um emulador). Nesse caso a transcodificação entrega RGBA, que todo GL lê.
- Uma textura vazar. O dono da textura GL é o `vkg::Texture`, e ele morre na thread de renderização, junto com a `QSGTexture` que a mostra.

## Abordagens (o formato do disco)

| | Disco | Ao carregar | Qualidade |
|---|---|---|---|
| **UASTC + RDO + zstd (a escolhida)** | ~2–3 bpp (~120 KB por 640²) | zstd → UASTC → ASTC 4×4, numa thread | ~ASTC 4×4 |
| ASTC 4×4 + zstd | ~5–7 bpp (~300 KB por 640²) | zstd e envio direto | ASTC 4×4 |
| WebP no disco, ASTC na carga | ~1 bpp (~40 KB por 640²) | WebP → RGBA → astcenc, na CPU, em toda carga | WebP mais ASTC (perda dupla) |

O usuário escolheu a primeira. Ela fica no meio no tamanho do disco e tem a qualidade do ASTC 4×4 com uma carga barata. Ela é maior no disco que o WebP de hoje (cerca de 3 vezes), mas 10 vezes menor que o BMP.

## O desenho

### 1. O `vkg` (Upper-Level-Vulkan): textura comprimida com mipmaps

- **`vkg::Format`** ganha `astc_4x4` (`GL_COMPRESSED_RGBA_ASTC_4x4_KHR`, `0x93B0`) ao lado do `rgba8`.
- **`Texture::Desc`** ganha os níveis: `std::span<const Level> levels`, cada `Level` com largura, altura e os bytes. O `pixels` de hoje continua como o caso de um nível só, em `rgba8`.
- **`Texture::create`:** um `glTexStorage2D` com o número de níveis, depois um `glCompressedTexSubImage2D` por nível (ou um `glTexSubImage2D` em `rgba8`). Com mais de um nível, o filtro de redução é `GL_LINEAR_MIPMAP_LINEAR`.
- **Recusas, antes de chamar o GL:**
  - bytes de um nível com tamanho diferente de `ceil(w/4) × ceil(h/4) × 16` (em ASTC) ou de `w × h × 4` (em `rgba8`);
  - um nível que não é a metade do anterior (arredondada para baixo, no mínimo 1);
  - `astc_4x4` sem a extensão.
- **`vkg::supports(Format)`:** lê as extensões pelo `glGetStringi` (carregado no `init`) e guarda a resposta.
- **Teste** no `vkl_example_gles` (EGL surfaceless, llvmpipe): um bloco ASTC "void-extent" escrito à mão (128 bits que dizem "a cor tal no bloco todo"), enviado, desenhado num `Target` e lido de volta. Os pixels têm de ter a cor do bloco. Um segundo teste confere que um nível de tamanho errado é recusado. Sem a extensão no llvmpipe, o teste do ASTC passa como `[SKIP]` dizendo por quê, e o de `rgba8` com mipmaps roda.

### 2. A stl (`owl-stl`): `owl::texture`, o KTX2 pela libktx

Fica na stl, porque depende de biblioteca C, e não do Qt (a regra do usuário). É um alvo novo, `owl::texture`, com a `ktx` 4.4.2 do vcpkg numa feature `texture` do port `owl`. O RAII envolve o `ktxTexture2` (o usuário: "Nas bibliotecas em C, faz um wrapper raii").

```cpp
namespace owl::texture {
enum class Gpu : std::uint8_t { kAstc4x4, kRgba8 };
struct Level { std::uint32_t width, height; std::vector<std::byte> bytes; };
struct Texture { Gpu format; std::vector<Level> levels; };  // levels[0] is the largest sent
struct EncodeOptions { int uastc_level = 1; float rdo_quality = 1.0F; int zstd_level = 18; };

// RGBA8 rows (owl::image's Image) → a KTX2 file: the full mip pyramid, UASTC + RDO + zstd.
std::expected<std::vector<std::byte>, Error> encode(const owl::image::Image& rgba, EncodeOptions = {});
// The file's base size, read from the header (no decompression).
std::expected<Size, Error> size(std::span<const std::byte> ktx2);
// From the smallest level that covers `side` (its longer side ≥ side) down to 1×1, as `format`.
std::expected<Texture, Error> transcode(std::span<const std::byte> ktx2, Gpu format, std::uint32_t side);
}
```

- A pirâmide é feita pela redução do `owl::image` (`scale.h`), um nível por vez, cada um a metade do anterior.
- O RGBA de fallback vem do mesmo arquivo: a libktx transcodifica o UASTC para RGBA32.
- **Testes (`tst_owltexture`):**
  - ida e volta com uma imagem de teste fotográfica da stl, transcodificada para RGBA, com PSNR ≥ 40 dB em relação à original;
  - o arquivo menor que 4 bits por pixel nessa imagem;
  - `transcode(…, side)` começando no nível certo (o menor que cobre `side`) e terminando em 1×1, com os bytes de ASTC de cada nível do tamanho certo;
  - um arquivo cortado ou que não é KTX2 dando erro, sem crash;
  - uma imagem de 1×1 e uma ímpar (333×77).

### 3. O app (OwlView): o `ThumbService` em KTX2 e na resolução nativa

- **Um arquivo por mídia:** `thumbs/v5/<sha1>.ktx2`. O `v4` (WebP/BMP) sai na limpeza de pastas antigas que já existe.
- **O tamanho pedido:** o `ThumbLevel.forPixels` passa a arredondar o lado maior do quadro, em pixels do aparelho, para cima, a múltiplos de 64, entre 64 e 2048. São poucos tamanhos, então o cache de pixmaps do QML continua pequeno. Os níveis fixos 128/256/640 saem.
- **A base do arquivo** é o maior tamanho já pedido para aquela mídia, limitado ao tamanho da própria imagem (nada é ampliado). Um pedido maior que a base, numa imagem que tem mais pixels, refaz o arquivo nesse tamanho.
- **O primeiro pedido (sem arquivo, ou com um menor que o pedido):**
  1. A imagem é decodificada no tamanho pedido, pelos decodificadores de hoje.
  2. Ela vai à tela na hora, em RGBA, como hoje.
  3. Depois, numa tarefa de baixa prioridade fora das threads de decodificação, o `owl::texture::encode` grava o `.ktx2` (escrito num `.part` e renomeado, como os de hoje).
  4. A próxima carga lê o arquivo.
- **As cargas seguintes:**
  - O `transcode(…, kAstc4x4, lado pedido)` roda na thread de leitura do disco.
  - A `ThumbResponse` devolve uma fábrica de textura própria (`CompressedTextureFactory`, `QQuickTextureFactory`).
  - O `createTexture()` dela roda na thread de renderização: chama o `vkg::init(QOpenGLContext::getProcAddress)` uma vez, cria o `vkg::Texture` com os níveis, e o mostra pelo `QNativeInterface::QSGOpenGLTexture::fromNative`.
  - Quando a `QSGTexture` é destruída, a textura GL morre junto, porque a fábrica deixa o `vkg::Texture` como filho dela.
- **Sem ASTC na GPU:**
  - Ao abrir a cena (`sceneGraphInitialized`), o app pergunta ao `vkg::supports(kAstc4x4)` e guarda a resposta num atômico.
  - Sem a extensão, ou sem contexto GL (os testes offscreen), o `transcode` pede `kRgba8`, e a fábrica é a do Qt para um `QImage`, como hoje.
- **A opção "Comprimir miniaturas"** (`Preferences::compressThumbs`, WebP ou BMP) sai, porque deixa de haver escolha. É uma decisão minha, já que o formato novo cobre as duas razões dela (o espaço e a qualidade).
- **Testes (Qt Test, com a tela):**
  - `tst_thumbservice`: um pedido de 300 px numa imagem de 2000 px grava um `.ktx2` de base 320; um de 700 refaz com base 704; um de 128 lê o mesmo arquivo sem refazer; uma imagem de 200 px pedida a 640 fica com base 200.
  - `tst_ui_…`: um quadro do mosaico mostra a miniatura e, na segunda carga, a imagem veio do `.ktx2`, conferida por um contador ou uma linha de log do serviço.
  - O caminho do ASTC na GPU só é provado no X11 da nuvem (se o Mesa tiver a extensão) e no celular. O X11 confere que não há erro de execução, e uma linha de log diz qual formato subiu.

## Riscos

- **O `fromNative` do Qt 6.12** é documentado como "suitable for 2D RGBA textures only".
  - Uma textura ASTC também é `GL_TEXTURE_2D` e é amostrada do mesmo jeito, mas o uso fica fora do documentado.
  - Se o Qt reclamar (no X11 ou no celular), a saída é a `QRhi` (`QRhiTexture::ASTC_4x4`), que é uma API semi-pública (`Qt6::GuiPrivate`). Nesse caso eu pergunto antes de seguir.
- **Os mipmaps:** o filtro de redução vem do sampler do Qt, não da textura GL. Então a `fromNative` recebe `TextureHasMipmaps`, e os `Image` das miniaturas ligam `mipmap: true`. Sem isso, o nível 0 é amostrado sem filtro, e a miniatura reduzida pisca.

## Restrições

- C++23, RAII, `std::expected`, sem `reinterpret_cast` (o `std::bit_cast` onde uma API C pede bytes), sem `new` solto no `vkg`.
- O `vkg` continua sem Qt e sem link com a libGLES: tudo pelo `init(getProcAddress)`.
- O app fixa o commit do Upper-Level-Vulkan pela stl (`OWL_VKL_COMMIT`), e o `REF` do port `owl` sobe a cada mudança da stl.
- Nada de gravar em disco na thread da GUI.
- Toda mudança do app sobe o patch do `VERSION`.
- Dependência nova: só a `ktx` do vcpkg, que já está no commit do vcpkg do app.
  - No celular, ela compila uma vez pelo vcpkg (para o triplet de Android e o do Termux).
  - Na nuvem, ela entra no cache do vcpkg depois da primeira execução.

## Fica para quem constrói

- O `uastc_level` e o `rdo_quality` finais, medidos no celular. O tempo de codificar uma página de 640 no A53 ainda não é conhecido, e a codificação é em segundo plano justamente por isso.
- Onde a tarefa de codificar roda: uma `owl::async` de baixa prioridade, ou a fila de baixa prioridade do `ThumbService`.
- Como a fábrica do Qt é escolhida quando não há GL, desde que os testes offscreen continuem mostrando as miniaturas.

## Para conferir no celular (o `TODO.md`)

- A rolagem do mosaico com 30+ miniaturas: a memória de textura antes e depois (`dumpsys meminfo` do app, a linha `GL mtrack`).
- O tempo de codificar uma página (o log), e o tamanho da pasta `thumbs/v5` contra o da `v4`.
- O mosaico em paisagem com duas colunas, nítido.
