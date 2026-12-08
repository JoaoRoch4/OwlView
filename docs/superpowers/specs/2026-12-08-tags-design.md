# O sistema de tags: um leitor só, o modelo e o índice

Data: 2026-12-08. Pedido do usuário: "abre um agente pra começar o sistema de tags", e no meio do trabalho: "usa um banco sqlite3". A razão, dita no mesmo dia: "as tags têm que estar funcionando sempre, porque no futuro vai ter pesquisa por tags, índice de tags e uma janela só para as tags". Esta é a primeira fatia: o levantamento, o modelo, o leitor único com os testes de ida e volta, e o esboço do índice. O índice em si não tem código ainda.

## O que existe hoje (levantamento)

### Quem grava e quem lê

- **`writeTags()`** (`src/library/post/tagfile.{h,cpp}`) é chamado só pelo `importPost()` (`src/library/post/postimport.cpp`). Quem chega lá é o `DownloadManager`: o download de um post pelo gallery-dl (`importGalleryRun`, gravação no lugar) e o "Fill in tags" de um arquivo que o usuário já tinha (`fillPost`, `TagWrite::kSafe`). Um arquivo que a gravação no lugar pode ter estragado é baixado de novo e importado sem gravar (`writeTags=false`: as tags ficam só no banco).
- **`readTags()`** (o do app) lê de volta o que o `writeTags()` grava, escolhendo o lugar pela extensão. Quem o chama: o próprio `writeTags()`, para conferir a gravação (e ele confere só o link do post e o número de tags, não as tags), e os testes `tst_tagfile` e `tst_postimport`. **Nada no app mostra, pesquisa ou indexa o que ele lê:** os downloads gravam, ninguém lê.
- **O banco** (`MediaDb`, `media.db`, SQLite3 do vcpkg) já guarda as tags dos downloads: `putPost()` grava `media` (o caminho, o link do post, o SHA-256, o md5), `tags (id, name, type)`, com o namespace em `type` (`""` para uma tag geral), e `media_tags (media, tag)`. `postOfFile()` e `postByUrl()` leem. O comentário do schema fala em tipos "artist, character, copyright, general, meta", mas o que o `putPost()` grava são os namespaces do app: `creator`, `series`, `character`, `meta`, `rating` e `""`.

### O que o `writeTags()` grava, formato por formato (o código de hoje)

| Formato (pela extensão) | Onde | O que fica gravado |
|---|---|---|
| MP4, M4V, MOV | TagLib, o `PropertyMap` do MP4 | `ARTIST` (os criadores), `COMMENT` (o link do post), `QTMP_TAGS` (uma entrada por tag, o texto `ns:nome`), `QTMP_POST`, `QTMP_SOURCE`, `QTMP_MD5`, `QTMP_SITE`, `QTMP_ID`. As chaves que a TagLib não conhece viram itens freeform do MP4 (no padrão da TagLib, `----:com.apple.iTunes:<chave>`) |
| WebM, MKV | TagLib, SimpleTags do Matroska | `ARTIST`, `URL` (o post), `KEYWORDS` (as tags separadas por `, `, uma vírgula num nome escrita `\,` e a barra `\\`), e as mesmas `QTMP_*` |
| JPEG, PNG, WebP, TIFF | XMP dentro do arquivo, pelo Exiv2 | `dc:subject` (bag com `ns:nome`), `lr:hierarchicalSubject` (bag com `ns\|nome`, ou só o nome de uma tag geral), `dc:creator` (seq), `dc:source` (o post) e os campos do app `qtmp:post`, `qtmp:source`, `qtmp:md5`, `qtmp:site`, `qtmp:id`, no namespace `https://qtmediaplayer.local/ns/1.0/` (`OWL_XMP_NAMESPACE`) |
| GIF | a extensão de aplicação `XMP DataXMP` da especificação do XMP, por um gravador próprio (`gifxmp.cpp`; nenhuma biblioteca grava XMP em GIF) | o mesmo pacote XMP |
| AVIF, HEIF, HEIC, JXL, BMP, TGA, ICO | um sidecar ao lado, `<arquivo>.<ext>.xmp` | o mesmo pacote XMP |
| Qualquer outro (MP3, FLAC, OGG, ...) | nada | nenhuma tag |

A tabela do design de 2026-11-25 (`2026-11-25-tags-do-imageboard-design.md`) dizia `----:org.qtmediaplayer:tags` para o MP4: o código grava `QTMP_TAGS` pelo `PropertyMap`. Vale o código.

### A janela de info

A seção Tags (os chips) mostra `stl::fileinfo::MediaInfoData::tags`. Hoje ninguém preenche esse campo: o `mediaInfoOf()` do owl-stl o deixa vazio (`.tags = {}`), e uma imagem passa pelo `pageOf(file)` sem modelo de mídia. **A seção Tags nunca aparece.** As tags do FFmpeg que chegam à janela são as do filme (título, artista, comentário...), na seção Movie, não as tags dos posts.

### O owl-stl

Antes desta fatia só o FFmpeg tinha embrulho (`src/fileinfo/ffmpeg/avinput`); o `classify.cpp` chamava o Exiv2 direto, e nada no owl-stl usava a TagLib. Os embrulhos da TagLib e do Exiv2 nascem aqui.

### Problemas que o levantamento achou

1. **O texto `ns:nome` é ambíguo.** Uma tag geral cujo nome começa com um dos cinco namespaces e dois-pontos (uma tag geral `creator:x`) volta como uma tag `creator`. No XMP o `lr:hierarchicalSubject` desfaria a dúvida, mas nenhum leitor o lê; no MP4 e no Matroska não há outro campo.
2. **A lista de namespaces é fechada.** Um namespace novo (o Hydrus aceita qualquer um, como `species:`) volta como uma tag geral com dois-pontos no nome.
3. **A conferência do `writeTags()`** compara só o link do post e o número de tags, não as tags.
4. **Duas inicializações do XMP do Exiv2.** O `tagfile.cpp` tem o seu `call_once`, e o owl-stl o dele: quando a janela de info ler tags numa thread enquanto um download grava em outra, as duas podem chamar `Exiv2::XmpParser::initialize()` ao mesmo tempo, e o Exiv2 diz que ela não é thread-safe.
5. **O GIF é lido inteiro na memória**, para gravar (no app) e para ler (aqui também, para ler igual ao app).
6. O comentário de `stl/fileinfo/mediainfowindowmodel.h` fala num sidecar `name.xmp`; o que o app grava é `<arquivo>.<ext>.xmp`.

## O modelo de tag

- **Uma tag é um namespace e um nome** (`stl::fileinfo::Tag`, como o `PostTag` do app). O namespace é um de cinco, os do gallery-dl organizados no estilo do Hydrus (design de 2026-11-25): `creator` (o `tags_artist`), `series` (`tags_copyright`), `character`, `meta` (`tags_metadata`) e `rating` (`safe`, `sensitive`, `questionable`, `explicit`); vazio é uma tag geral.
- **O texto** de uma tag é `ns:nome`, ou só o nome de uma tag geral. Na leitura, o texto só se divide quando começa com um dos cinco namespaces seguido de dois-pontos: `re:zero` é uma tag geral, e `Creator:x` também (os namespaces são escritos em minúsculas).
- **Caixa e escrita:** o nome fica como o board o escreve (`blue_sky`, minúsculas, sublinhado no lugar do espaço), e nada é trocado na leitura. A comparação sem caixa, se o usuário quiser, é do índice, não do leitor (pergunta 4).
- **Separadores:** `:` entre o namespace e o nome no texto; `|` no `lr:hierarchicalSubject` do XMP (a árvore do digiKam e do Lightroom); `, ` no `KEYWORDS` do Matroska, com `\,` e `\\` dentro de um nome. Nos outros lugares, uma entrada por tag (a lista do `QTMP_TAGS`, o bag do `dc:subject`).
- **Uma tag é o texto do usuário:** ao contrário dos campos da janela, o leitor não apara nem descarta nada como "desconhecido" (o `presentText()` do owl-stl jogaria fora uma tag chamada `none`). Só o `KEYWORDS` do Matroska apara os espaços em volta de cada nome, como o app faz.

## O leitor único

**Onde:** no owl-stl, `stl::fileinfo::readTags()` (`packages/owl-stl/include/stl/fileinfo/tags.h`, alvo `owl-stl::fileinfo`), em C++ puro, sem Qt. É o mesmo leitor para a janela de info agora e, depois, para a pesquisa, o índice e a janela de tags, e para os outros apps do owl-stl (o terminal, o editor). Nada nele conhece banco: quem indexa chama o leitor e grava.

**A API** (`namespace stl::fileinfo`):

- `readTags(location)` → `std::optional<TagData>`: as tags (`std::vector<Tag>`, na ordem do arquivo) e o que o app grava do post (`post`, `source`, `site`, `id`, `md5`). `std::nullopt` quando o arquivo não guarda nem tags nem post, quando `location` é uma URL, quando o arquivo não pode ser lido, ou quando a biblioteca do formato está desligada. Nunca lança exceção.
- `tagFromText()`, `Tag::text()`, `tagsOfKeywords()`, `tagFormatOf()`, `sidecarOf()`: as regras do modelo, as mesmas do app.
- `addTags(tags, file, media)`: põe as tags no que a janela de info mostra (o texto de cada uma em `MediaInfoData::tags`, sem repetir) e o link do post como a origem do arquivo, quando ele não tem uma.
- `setUpXmp()`: inicializa o XMP do Exiv2 e registra o namespace do app, uma vez por processo.
- `kTagNamespaces`, `kOwlXmpNamespace`, `kOwlXmpPrefix`.

**Por dentro**, no padrão do pacote: um embrulho por biblioteca, privado, que transforma tudo em `std::string` e nunca deixa escapar um tipo da biblioteca nem uma exceção.

- `src/fileinfo/taglib/properties.{h,cpp}` (`stl::fileinfo::taglib`): o `PropertyMap` de um arquivo, em UTF-8, sem ler as propriedades de áudio.
- `src/fileinfo/exiv2/xmp.{h,cpp}` (`stl::fileinfo::exiv2`): o XMP dentro de uma imagem, ou um pacote decodificado; todo `Exiv2::Error` (e qualquer outra exceção de um arquivo corrompido) vira `std::nullopt`; só caminhos locais, nunca a rede.
- `src/fileinfo/image/gifxmp.{h,cpp}` (`stl::fileinfo::image`): o pacote da extensão XMP de um GIF, a metade de leitura do `gifxmp.cpp` do app, em C++ puro, com o mesmo percurso de blocos (um GIF sem o byte final `0x3B` não é lido, como no app).

**Por extensão, como o `writeTags()`:** o leitor escolhe o lugar pela extensão, porque é assim que o gravador escolheu. Pelo conteúdo daria errado: o BMFF do Exiv2 toma todo MP4 por imagem (`classify.cpp`), e o Exiv2 não lê o XMP de um GIF.

**Os interruptores:** sem `OWL_STL_TAGLIB`, o MP4 e o Matroska dão `std::nullopt`; sem `OWL_STL_EXIV2`, o XMP de dentro, o GIF e o sidecar também. O leitor compila do mesmo jeito. No OwlView os três são obrigatórios (o `cmake/owlstl.cmake` para o configure, o `InfoReader` tem um `static_assert`), então ali uma tag nunca some por uma biblioteca desligada.

**O custo:** só metadados de arquivos locais, barato o bastante para quando o Info abre. A exceção é o GIF, lido inteiro, como o app faz para gravar.

## A ida e volta com o `writeTags()`

O `tst_fileinfotags` (Qt Test, na nuvem) é o contrato entre os dois:

- **A ida e volta:** o `writeTags()` de verdade grava nas oito fixtures de `tests/data/tags` (MP4, WebM, JPEG, PNG, WebP, TIFF, GIF, AVIF), copiadas para uma pasta temporária, e o owl-stl lê de volta as mesmas tags com os mesmos namespaces, o post, a origem, o md5, o site e o id, **na mesma ordem em que o `readTags()` do app lê**. As tags de borda vão junto: `re:zero` (geral, com dois-pontos), `none` (uma "palavra desconhecida" que é tag), uma vírgula e uma barra invertida, e um nome fora do ASCII.
- **O que mantém os dois iguais:** o `tagFormatOf()` de cada extensão, o `tagFromText()` contra o `postTagFromText()` do app, os cinco namespaces, e o namespace XMP do owl-stl igual ao `OWL_XMP_NAMESPACE`, com o mesmo prefixo no pacote que o app grava.
- **Outro app:** um sidecar com só `dc:subject` e `dc:source` (como o do digiKam) é lido também.
- **Nada para ler:** as fixtures sem tags, ruído com cada extensão, um sidecar de ruído, um arquivo que não existe, uma URL, um `.txt` e um GIF cortado antes do fim dão `std::nullopt`, sem exceção.
- **A janela:** o `addTags()` põe cada tag uma vez e não troca uma origem que o arquivo já tem.

**Para haver de fato um leitor só** (a fatia seguinte): o `readTags()` do app passa a ser um adaptador do owl-stl (`QString` para `std::string` e de volta), e o `tagFormatOf()` e o `postTagFromText()` do app passam a ser os do owl-stl. Isso exige ligar o `owl-stl::fileinfo` aos testes que compilam o `tagfile.cpp` (`tagfile`, `postimport`, `downloadmanager`). Nesta fatia o `tagfile.cpp` não mudou: os arquivos já baixados continuam lidos como sempre.

## Ligar o leitor na janela de info

O `src/media/info/` é de outra sessão agora; esta é a mudança que ela faz quando quiser as tags na janela:

1. Em `InfoReader::Read`, um campo `std::optional<stl::fileinfo::TagData> tags;`.
2. Em `InfoReader::read()`, para um arquivo local (depois do `readFile()`): `answer.tags = fi::readTags(location);`.
3. Em `InfoReader::word()`: copiar o `read_.file` e o `MediaInfoData` (do `mediaInfoOf()` para vídeo e áudio, vazio para o resto), chamar `fi::addTags(*read_.tags, file, media)` quando houver tags, e passar os dois ao `pageOf()`. Uma imagem precisa de uma página de mídia (hoje é `pageOf(file)`), senão as tags dela não aparecem.
4. No `main()`, antes das threads: `stl::fileinfo::setUpXmp()`; e o `setUpExiv2()` do `tagfile.cpp` passa a chamar o mesmo, para haver uma inicialização só (problema 4).

## O índice (esboço, sem código): SQLite3

O usuário pediu um banco SQLite3, e o app já tem um: o `media.db` do `MediaDb` (o SQLite3 do vcpkg, uma conexão atrás de um mutex, nunca escrito da thread da GUI), que já guarda as tags dos downloads em `tags` e `media_tags`. A proposta é o índice morar nele, numa versão 3 do schema que só acrescenta (como a 2 fez), com o leitor do owl-stl alimentando o banco.

**O schema 3 (esboço):**

```sql
-- O nome sem caixa, para a busca e o autocompletar por prefixo.
ALTER TABLE tags ADD COLUMN folded TEXT;
CREATE INDEX tags_by_folded ON tags (folded, type);
-- De onde veio cada ligação: 'post' (o download, como hoje),
-- 'file' (lida do arquivo pelo readTags()), 'user' (a janela de tags).
ALTER TABLE media_tags ADD COLUMN origin TEXT NOT NULL DEFAULT 'post';
-- Quantos arquivos cada tag tem: o índice e a ordem do autocompletar.
CREATE VIEW tag_counts AS
  SELECT tag, COUNT(*) AS files FROM media_tags GROUP BY tag;
```

**Como ele se enche:**

1. Os downloads, pelo `putPost()`, como hoje (`origin = 'post'`).
2. As varreduras: o `MediaIndex` já grava os fatos de cada arquivo em `files` (tamanho, data). Quando um arquivo de um formato com tags é novo ou mudou desde a última varredura, a mesma thread chama o `readTags()` e grava as tags (`origin = 'file'`). Um arquivo sem tags não grava nada.
3. A janela de info, quando lê as tags de um arquivo, pode atualizar o índice dele de passagem (opcional).

**O que ele responde:**

- A pesquisa (E e NÃO): os `media` que têm todas as tags pedidas (`GROUP BY media HAVING COUNT(DISTINCT tag) = N`) menos os que têm alguma das proibidas (`EXCEPT`).
- O índice de tags: cada namespace com as suas tags e a contagem (`tag_counts`), em ordem.
- O autocompletar: o prefixo em `folded` (`folded >= 'abc' AND folded < 'abd'`, pelo índice B-tree). Uma busca no meio do nome pediria o FTS5 com `trigram`, que exige a feature `fts5` do `sqlite3` no vcpkg.
- A identidade de um arquivo continua a do `media` (o caminho, o fingerprint e o SHA-256), então um arquivo movido fora do app é achado de novo pela varredura.

**A fonte da verdade** proposta é o arquivo: as tags viajam com ele (para o PC, para outro app), e o banco é um índice que pode ser refeito lendo os arquivos de novo (pergunta 8).

## Tarefas seguintes (no lugar do `TODO.md`, que é de outra sessão agora)

1. Ligar o leitor ao `InfoReader` (a seção acima), com uma página de mídia para imagens.
2. O `readTags()` do app como adaptador do owl-stl; o `tagFormatOf()` e o `postTagFromText()` únicos.
3. Uma inicialização só do XMP do Exiv2 (`setUpXmp()` no `main()` e no `tagfile.cpp`).
4. O índice no `media.db` (schema 3), depois da resposta à pergunta 1.
5. O comentário do schema do `MediaDb` com os namespaces de verdade (`creator`, `series`, `character`, `meta`, `rating`).
6. O comentário de `stl/fileinfo/mediainfowindowmodel.h`: o sidecar é `<arquivo>.<ext>.xmp`.
7. O `writeTags()` conferir as tags lidas de volta, não só o número delas.
8. O `owl-fileinfo-dump` mostrar as tags de um arquivo, para conferir arquivos reais.

## Perguntas para o usuário (da mais importante para a menos; uma por vez)

1. **Onde fica o índice de tags, e quando ele entra?** No `media.db` que o app já tem (SQLite3, que já guarda as tags dos downloads nas tabelas `tags` e `media_tags`), ou num banco SQLite3 só para tags? E ele vem na próxima fatia, ou depois de a janela de info mostrar as tags? (A proposta: o `media.db`, schema 3, depois da janela.)
2. **Refazer o `writeTags()` ou manter o formato de hoje?** Manter deixa legíveis os arquivos já baixados e é o que esta fatia fez. Refazer resolveria a ambiguidade do `ns:nome` (problema 1), por exemplo gravando também a árvore `ns|nome` no MP4 e no Matroska, como o XMP já tem. (A proposta: manter, e só acrescentar o que faltar, sem mudar o que já existe nos arquivos.)
3. **Os namespaces:** a lista fechada de cinco de hoje, ou aberta no estilo do Hydrus, em que qualquer `palavra:` vira namespace (e `re:zero` passaria a ser o namespace `re`)?
4. **Maiúsculas e minúsculas:** a pesquisa ignora a caixa (`Blue_Sky` acha `blue_sky`)? (A proposta: guardar como veio e ignorar a caixa só na busca.)
5. **Tags do usuário:** a janela só de tags vai deixar acrescentar e tirar tags à mão? Se sim, elas vão para o arquivo (pelo `writeTags()`) e para o banco.
6. **Tags de outros apps:** além do `dc:subject` (que o leitor já lê), ler também as Keywords do IPTC, o `lr:hierarchicalSubject`, e o sidecar `.xmp` de qualquer arquivo (um vídeo com o `.xmp` do digiKam ao lado)?
7. **Áudio:** gravar e ler tags também em MP3, FLAC e OGG? Hoje nenhum formato de áudio recebe tags.
8. **A fonte da verdade:** o arquivo (o banco se refaz lendo os arquivos) ou o banco (uma tag tirada no app some do índice mesmo que o arquivo ainda a tenha)?
