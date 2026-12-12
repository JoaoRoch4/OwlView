# owl: metadados e serialização próprios

Desenho de 2026-12-12. Pedidos do usuário, na ordem em que chegaram:

- "Primeiro monta o cache json pelo reflect e deixa o sqlite pra salvar e ler pra longo prazo e quando o app estiver em segundo plano e sem travar a interface"
- "Usa o owl-stl file index"
- "Eu queria uma mega lib de metada no owlstl combinando varias bibliotecas e substituir as serializaçoes feitas pelo qserialize e qreflection por uma lib proprietaria ai deixa o serialize do qt só pro qml enxergar"
- Depois da proposta: "Sim exatamente e cria todos os campos e o exiv2 e ffmpeg juntos conseguem ler e tambem uma biblioteca para escrever modificar os metadados"
- Depois do desenho: "Usa binario em vez de json"

## Para que serve

- **A tela nunca espera o disco nem o banco.** O que ela lê de um arquivo (data, tamanho, pasta) vem da memória, carregada de um arquivo binário. O SQLite fica para o longo prazo e é gravado fora da tela, de uma vez, quando o app vai para segundo plano.
- **Um formato só, nosso.** O OwlView e o maestro gravam e leem pelo owl-stl. O Qt (`Q_PROPERTY`, `Q_GADGET`, `QML_VALUE_TYPE`) fica só para o QML enxergar os dados. Nada é gravado pelo `QSettings`.
- **Os metadados num lugar só.** O `owl::fileinfo` lê tudo o que a Exiv2, o FFmpeg e a TagLib sabem ler de um arquivo, e escreve e modifica os metadados pelo mesmo caminho.

## O que é e o que não é

**É:**

- `owl::serial` no owl-stl: `save` e `load` de uma struct, em binário (MessagePack), sobre o reflect-cpp.
- O cache `files.bin` dos fatos dos arquivos no app, com o SQLite gravado em segundo plano.
- As preferências e os estados pequenos fora do `QSettings`.
- `owl::fileinfo` lendo todos os campos e escrevendo metadados.

**Não é:**

- Um serializador escrito do zero. O usuário escolheu a camada sobre o reflect-cpp (opção A).
- Trocar o SQLite: a busca por texto (FTS5), as tags e o cruzamento entre elas continuam nele.
- Tirar o Qt do QML: os value types e as propriedades continuam, só deixam de servir para gravar.

**Falharia mesmo funcionando se:**

- uma gravação acontecesse na thread da tela (regra do `CLAUDE.md`, os ANRs de 2026-10-18);
- um dado se perdesse quando o Android mata o app em segundo plano;
- o `owl-stl` passasse a depender do Qt;
- escrever metadados num vídeo grande fizesse uma cópia inteira dele sem o usuário pedir (a regra do `tagfile.h`, 2026-11-25).

## Restrições

- **owl-stl sem Qt,** C++23, compila com a libc++ 21 do Termux e com a libstdc++ 14 da nuvem do maestro. Nada de `std::chrono::parse` (a libc++ 21 não tem).
- **Uma mudança no owl-stl só chega aos dois projetos com um commit em cada um:** o `REF` e o `SHA512` do port `owl`.
- **O OwlView ainda usa o port antigo** (`ports/owl-stl`, `find_package(owl-stl)`, o commit `daf3884`). O maestro já usa o novo (`ports/owl`, a feature `term`).
- **Os caches da nuvem:** uma dependência nova do vcpkg muda o hash ABI só das bibliotecas que dependem dela. O reflect-cpp já é compilado para o app; no owl, ele entra pela feature nova.
- **Os testes rodam na nuvem.** Toda adição ao app é testada no Qt Test, inclusive pela tela.
- **O `VERSION` sobe a cada commit que muda o app.**

## As abordagens

Do serializador, decididas com o usuário:

- **A. `owl::serial` sobre o reflect-cpp.** API nossa, gravação atômica, a cópia `.bad`, os adaptadores das datas; o reflect-cpp faz o trabalho. **Escolhida.**
- **B. Um serializador do zero.** Código todo nosso, mas muito mais trabalho para igualar a velocidade do reflect-cpp.

Do formato (o usuário: "Usa binario em vez de json"), entre os binários que o app já compila do reflect-cpp:

- **MessagePack** (`rfl::msgpack`). Guarda o nome de cada campo, então um campo novo ou retirado não invalida um arquivo antigo (`rfl::DefaultIfMissing`), e é menor e mais rápido de ler que o JSON. **Escolhido.**
- FlexBuffers ou CBOR: também guardam os nomes; nenhuma vantagem sobre o MessagePack aqui, e as ferramentas para abrir um arquivo à mão são menos comuns.
- YAS, cereal ou Cap'n Proto: mais rápidos, mas gravam por posição ou pedem um esquema. Um campo novo invalidaria todo arquivo antigo das listas e das preferências.

O JSON continua só para ler a olho: o `owl::serial::toText` converte qualquer struct, para o log e a ponte de debug.

Dos campos de metadados:

- **Campos tipados para o que tem nome conhecido, e uma lista com tudo.** Cada grupo (EXIF, IPTC, XMP, o contêiner e cada faixa do FFmpeg, as tags da TagLib) tem as suas structs com os campos que o app mostra ou escreve. Ao lado, uma lista `raw` com todo par chave e valor que a Exiv2 e o FFmpeg devolvem, para nenhum campo se perder. **Escolhida:** cumpre "todos os campos" sem milhares de membros de struct.
- Só a lista crua: o app teria de saber o nome de cada chave da Exiv2.
- Só campos tipados: a Exiv2 conhece milhares de chaves (as makernotes de cada fabricante); uma struct com todas é impraticável e quebra a cada versão.

## As partes, na ordem

### 1. O OwlView no port novo do owl

- O `ports/owl-stl` do OwlView dá lugar ao `ports/owl` do maestro (o mesmo `portfile.cmake` e o mesmo `vcpkg.json`), com as features `fileinfo` e, depois, `serial`.
- O `find_package(owl-stl)` e os alvos `owl-stl::*` passam aos nomes novos; o `cmake/owlstl.cmake` acompanha.
- Os testes `tst_hdelegate` e `tst_fileinfo*` continuam passando.
- Sem mudança de comportamento.

### 2. `owl::serial`

No owl-stl, a feature `serial` (depende do `reflectcpp` com a feature `msgpack`), headers em `include/owl/serial/`:

- `template <class T> std::expected<T, Error> load(const std::filesystem::path&)`: lê com `rfl::DefaultIfMissing`, para um campo novo não invalidar um arquivo antigo. Um arquivo ilegível vira `<nome>.bad` ao lado, e o erro diz por quê.
- `template <class T> std::expected<void, Error> save(const std::filesystem::path&, const T&)`: grava num temporário na mesma pasta, faz `fsync` e renomeia por cima. Um app morto no meio deixa o arquivo antigo inteiro.
- `toBytes` e `fromBytes`, os mesmos em memória (uma coluna do SQLite); `toText`, a struct em JSON para ler a olho (o log, a ponte de debug).
- `writeFile(path, std::span<const std::byte>)`: a gravação atômica sozinha (temporário, `fsync`, renomear), para quem já tem os bytes. O `save` a usa.
- `Error` é um struct com o tipo (não existe, ilegível, sem espaço, sem permissão) e a mensagem.
- Adaptador do `std::chrono::system_clock::time_point`: um inteiro de milissegundos desde 1970 (sem `std::chrono::parse`).
- As funções são `[[nodiscard]]`. Nenhuma trava: quem chama decide a thread.

No app:

- O `StateFile` continua com o snapshot na thread da tela (os bytes) e a gravação na thread dele, mas grava pelo `owl::serial::writeFile` no lugar do `QSaveFile`. Os donos das listas passam do `rfl::json` direto ao `owl::serial::toBytes`/`fromBytes`, e o `.bad` passa a ser do owl.
- **As listas mudam de arquivo:** `playlists.json` vira `playlists.bin`, e assim cada uma. Na primeira abertura sem o `.bin`, o `.json` é lido uma vez e gravado como `.bin`; o `.json` não é apagado (volta, se o usuário instalar uma versão anterior).
- O `qtreflect.h` (o `QString` para o reflect-cpp) fica no app: o owl não conhece o Qt.

### 3. O cache `files.bin` dos fatos

- **O que guarda:** um `owl::fileinfo::FileInfoData` por arquivo que o índice achou (o caminho, o tamanho, as datas, a pasta, o tipo), num `std::vector` dentro de um struct com um número de versão.
- **Onde:** na pasta de dados do app, ao lado das listas (não na de cache: é a fonte rápida do app, e o Android pode limpar a de cache).
- **Na abertura:** uma thread lê o arquivo e entrega o mapa (caminho → fatos) à thread da tela numa troca só. Até chegar, as ordenações usam a ordem do nome.
- **Quem lê:** as ordenações por data, tamanho e pasta (o `PlaylistModel` e o `PlaylistSearch`) leem só o mapa. O `MediaDb::factsOf` sai da thread da tela.
- **Um arquivo que o mapa não tem:** entra na ordenação sem fatos (no fim), e o caminho vai a uma fila. Uma thread o lê pelo `owl::fileinfo::readFile`, o mapa recebe o resultado, e a lista se reordena uma vez quando a fila esvazia.
- **Quem escreve:** o `MediaIndex` atualiza o mapa a cada arquivo achado, movido ou apagado, e marca o que mudou.
- **O SQLite:** quando o app sai da tela (`QGuiApplication::applicationStateChanged`, fora de `ApplicationActive`), uma thread grava o `files.bin` e manda ao banco o que mudou, numa transação. Ao voltar, nada é relido.
- **Se o Android matar o app:** fica o arquivo da última saída; o próximo passeio do índice refaz o resto, e o banco recebe na saída seguinte.
- **Duas fontes de fatos:** o `ThumbService` tem o seu `thumbs/v3/facts.json` (formato, duração, fps). Ele fica como está nesta parte.

### 4. As preferências e os estados pequenos

- Os nove lugares do `QSettings` (o `Preferences`, os modos do `TileLayout`, a ordem do `HomeFeed`, o `FileBrowser`, o `DownloadManager`, o yt-dlp, o `PlaylistSearch`, a aba do `MediaLists`) passam a um `settings.bin`, um struct com uma seção por dono.
- Grava pelo `StateFile`. O `Preferences` continua com as suas `Q_PROPERTY` para o QML.
- **A migração:** na primeira abertura sem o `settings.bin`, os valores do `QSettings` são lidos uma vez, gravados no `settings.bin` e não são mais lidos. O arquivo do `QSettings` não é apagado (volta, se o usuário instalar uma versão anterior).

### 5. `owl::fileinfo` lê todos os campos

Uma entrada só: `std::expected<Metadata, Error> owl::fileinfo::read(std::string_view path, ReadOptions)`, numa thread do chamador. Ela chama os leitores que o owl já tem (o `readFile` e os do vídeo e das tags), que continuam públicos. O `Metadata` junta:

- `file`: o `FileInfoData` de hoje.
- `media`: o `MediaInfoData` de hoje (título, avaliação, comentário…).
- `video`: o `VideoInfoData` de hoje (contêiner, faixas, capítulos, HDR, tags).
- `audio`: as tags da TagLib (o que o `PropertyMap` dela tem com nome conhecido: artista, álbum, faixa, ano, gênero, compositor, letra, capa).
- `exif`: os campos com nome da câmera e da foto, tipados:
  - a câmera: fabricante, modelo, número de série, lente (fabricante, modelo, número de série);
  - a exposição: tempo, abertura, ISO, distância focal e a de 35 mm, programa, modo, compensação, medição, flash, balanço de branco, cena;
  - as datas: original, digitalizada e modificada, com o fuso (`OffsetTime*`);
  - a imagem: largura, altura, orientação, espaço de cor, resolução;
  - a autoria: artista, copyright, software, descrição;
  - o GPS: latitude, longitude, altitude, direção, velocidade, a data e a hora.
- `iptc`: título, legenda, palavras-chave, autor, crédito, fonte, cidade, estado, país, data de criação.
- `xmp`: o Dublin Core (título, descrição, criador, assunto, direitos), o `xmp:` (avaliação, rótulo, ferramenta, datas), o `photoshop:` (cidade, país, crédito, fonte, instruções) e o `lr:hierarchicalSubject`.
- `raw`: a lista com tudo, um `RawField` por chave que a Exiv2 (EXIF, IPTC, XMP, makernotes incluídas) e o FFmpeg (o dicionário do contêiner, de cada faixa e de cada capítulo) devolvem: de onde veio, a chave como a biblioteca a escreve (`Exif.Photo.FNumber`, `format:creation_time`, `stream:1:language`), o valor em texto e o tipo da biblioteca.

Os formatos:

- As fotos (JPEG, PNG, WebP, TIFF, GIF) e os RAW que a Exiv2 lê, pela Exiv2.
- HEIF, AVIF, JXL e CR3 pela Exiv2 com a feature `bmff` (o app já a liga).
- Vídeo e áudio pelo FFmpeg, e as tags de áudio pela TagLib.
- Um `.xmp` ao lado do arquivo é lido e juntado.

`ReadOptions` diz o que ler (`withRaw`, `withCovers`), para a janela de Info não pagar pela lista crua quando não a mostra.

A janela de Info do app mostra as seções novas (Câmera, Exposição, Localização, IPTC) e uma seção "Todos os campos" com a lista crua, fechada por padrão.

### 6. `owl::fileinfo` escreve e modifica metadados

`std::expected<void, Error> owl::fileinfo::write(std::string_view path, const Changes&, WriteOptions)`:

- **`Changes`:** os mesmos campos tipados do `Metadata`, cada um `std::optional` (vazio = não muda), mais `remove` (as chaves a apagar) e `rawSet` (chave crua → valor, para o que não tem campo tipado).
- **Por onde escreve,** como o `tagfile.cpp` decide hoje:
  - JPEG, PNG, WebP, TIFF: EXIF, IPTC e XMP pela Exiv2, no arquivo;
  - GIF: o XMP na extensão de aplicação (o `gifxmp` que o owl já lê);
  - HEIF, AVIF, JXL: um `.xmp` ao lado (a Exiv2 não escreve BMFF);
  - MP4, M4V, MOV, MKV, WebM, MP3, FLAC, OGG, M4A: pela TagLib;
  - o que nenhuma delas escreve (AVI, TS…): recusado com um erro, a menos que `WriteOptions::remux` seja ligado; então o FFmpeg copia as faixas para um temporário com os metadados novos e o troca pelo original.
- **A segurança** (a regra do usuário de 2026-11-25, que hoje está no `tagfile.h`): com `WriteOptions::safe`, um arquivo até 64 MB é escrito numa cópia ao lado e trocado depois de lido de volta; acima disso, no lugar. Sempre lido de volta depois; numa falha, a cópia sai e o arquivo fica como estava.
- **O app:** o `tagfile.cpp` vira a tradução do `PostInfo` para um `Changes` e chama o `write`. Uma edição de metadados pela janela de Info fica para depois desta parte (abaixo).

## O que fica para quem constrói

- Os nomes dos tipos e arquivos dentro de `include/owl/serial/` e de `include/owl/fileinfo/`, seguindo o estilo do owl-stl.
- A lista exata das chaves da Exiv2 de cada campo tipado (a documentação da Exiv2 0.28 é a referência).
- Como a janela de Info desenha as seções novas, nas regras do `docs/design.md`.

## Fica para depois

- A edição de metadados pela janela de Info (o que se edita, como se confirma).
- Juntar o `facts.json` do `ThumbService` ao `files.bin`.
- O maestro gravar pelo `owl::serial` (o `.maestro.yaml` e as configurações dele são YAML; mudar o formato é decisão dele).

## Os testes

- **owl-stl:** os testes do `owl::serial` (ida e volta de cada tipo, o campo que falta, o arquivo ilegível virando `.bad`, a gravação interrompida deixando o antigo) e os do `read`/`write` com arquivos de exemplo gerados no próprio teste (um JPEG com EXIF e GPS, um PNG com XMP, um MP4 e um MKV com tags, um MP3).
- **App:**
  - `tst_statefile` pelo `owl::serial`, e a migração de uma lista `.json` para `.bin`;
  - `tst_settingsmigration` (os valores do `QSettings` chegam ao `settings.bin` uma vez);
  - o do mapa de fatos e da fila de desconhecidos;
  - um de tela que ordena uma gaveta por data com o banco travado por outra thread: a lista responde;
  - um de tela que abre a janela de Info de uma foto com EXIF e confere as seções novas.

## Minhas decisões, para o usuário conferir

1. O formato é o MessagePack, e as listas em JSON de hoje passam para `.bin` com a migração única (o `.json` fica).
2. O `files.bin` fica na pasta de dados, não na de cache.
3. Até o mapa chegar na abertura, as ordenações usam o nome; um arquivo sem fatos vai para o fim e é lido numa fila.
4. As datas gravadas pelo owl são milissegundos desde 1970.
5. O `QSettings` antigo não é apagado depois da migração.
6. A LibRaw não entra no owl: a Exiv2 já lê o EXIF dos RAW, e a LibRaw continua só decodificando as fotos no app.
7. Formatos que nem a Exiv2 nem a TagLib escrevem são recusados, a menos que o chamador peça o remux do FFmpeg.
8. O `facts.json` do `ThumbService` continua separado nesta rodada.
