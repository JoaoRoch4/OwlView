# As tags dos posts dos imageboards: gallery-dl, dentro do arquivo e num banco no estilo Hydrus

Data: 2026-11-25. Pedido do usuário, em conversa (brainstorming).

## Por quê

O usuário quer uma biblioteca pessoal dos posts que baixa dos boorus, **no estilo do Hydrus Network**: cada arquivo reconhecido pelo conteúdo, com as tags do post separadas por namespace, pesquisável depois. As tags ficam **dentro do próprio arquivo** (elas viajam com ele, para o PC ou para outro app), e também no banco do app (`MediaDb`), que é o que a busca vai ler. O `.json` que o gallery-dl escreve é só um **cache temporário**: serve para levar os metadados do gallery-dl até o app e depois sai.

## Objetivos

1. Um download do Image Board Helper que traz o link do post é baixado pelo **próprio gallery-dl** (o arquivo e o `.json` do post num passo só), não pelo yt-dlp.
2. As tags do post são **organizadas por namespace** e gravadas **dentro do arquivo**, no melhor formato de cada tipo (tabela abaixo).
3. O arquivo, o post e as tags são registrados no `MediaDb`: hashes, URLs, tags com namespace.
4. O `.json` vive numa pasta de cache e é apagado depois de importado (também depois de uma falha, na próxima limpeza).
5. A conversão para 1080p (⚡, `ReduceManager`) leva as tags para o arquivo convertido.
6. Ler as tags de volta de um arquivo (o leitor de cada formato), para os testes e para uma reimportação futura.

## Fora deste trabalho

- **A busca por tags na tela** (E/NÃO, autocompletar): é a parte 3, com um design próprio.
- Siblings e parents de tags, avaliações, inbox/arquivo do Hydrus.
- Importar arquivos que já estão no celular.
- Áudio (raro nos boorus).

## O que seria um fracasso mesmo funcionando

- **Estragar um arquivo** ao gravar as tags. Toda gravação é testada por formato, e um arquivo que o leitor não consegue reler depois da gravação volta para a cópia original.
- **Perder o download** porque as tags falharam. Se o gallery-dl falhar, o download segue pelo caminho de hoje (yt-dlp ou curl, com o link do arquivo), sem tags. Se a gravação no arquivo falhar, o arquivo fica como veio, e as tags vão só para o banco.
- Gravar em disco na thread da GUI (regra do projeto).
- Mudar alguma coisa nos downloads que não são de imageboard.

## Restrições

- **O Python do app** é o do youtubedl-android: 3.12.11 com OpenSSL 3.5.2, sem o `requests` (o teste descartável de 2026-11-25 achou só o `Cryptodome` e o `mutagen`). O app leva o gallery-dl e as dependências dele (`requests`, `urllib3`, `idna`, `charset_normalizer`, `certifi`: 12 MB de Python puro, uns 3–4 MB comprimidos) num zip próprio, com versões fixadas. Os certificados vêm do `certifi`.
- **Bibliotecas** (no `vcpkg.json` desde `3a9f922`): TagLib 2.3.1 (`LGPL-2.1-only OR MPL-1.1`) e Exiv2 0.28.9 com `xmp` e `png` (**GPL-2.0-or-later**: tudo bem enquanto o APK for só do usuário; se um dia for publicado, o app inteiro vira GPL).
- **O contrato com o script** (`types/qtmediaplayer.d.ts`, cópia em `src/ts/contract.d.ts`) muda nos dois repositórios juntos.
- O `MediaDb` é uma conexão atrás de um mutex, para qualquer thread, e nunca é escrito da thread da GUI.
- Toda adição é testada no Qt Test, na nuvem.

## Caminhos considerados

**Como rodar o gallery-dl no app:**
- **(Escolhido) O app executa o `libpython.so` do youtubedl-android** como processo, com o zip do gallery-dl no `PYTHONPATH`: `python -m gallery_dl …`. Foi o que o teste descartável fez, com sucesso (um post do safebooru com o `.json` em 6,7 s).
  **Um subprocesso por download** (escolha do usuário, 2026-11-25), o modelo do yt-dlp hoje: o Python abre quando o download começa e sai quando ele termina, devolvendo toda a memória ao Android; cancelar mata o processo na hora; uma falha do Python não derruba o app. Com 4 downloads ao mesmo tempo, 4 processos (estimativa: 30–60 MB de trabalho cada, só enquanto baixam; a cópia em disco e o código da `libpython` são um só).
- O Python dentro do app (`dlopen` da `libpython3.12.so.1.0`, um subinterpretador por script, PEP 684): o mesmo tamanho de APK, mas memória que fica presa no app, cancelamento só por exceção injetada, e uma falha do Python derruba o app. Só compensaria com muitos scripts rodando ao mesmo tempo, o tempo todo.
- A API do youtubedl-android só roda o yt-dlp: não serve.
- Reescrever as APIs dos boorus em C++: perderia os cerca de 100 sites que o gallery-dl já entende e as correções que ele recebe.

**Onde gravar as tags no arquivo** (escolha do usuário: "cada formato com a melhor opção"; as ferramentas são escolha do Claude):

| Formato | Ferramenta | O que fica gravado |
|---|---|---|
| MP4/M4V/MOV | TagLib (MP4) | `©ART` = os `creator:` (separados por `; `), `©cmt` = o link do post, e um campo freeform `----:org.qtmediaplayer:tags` com uma entrada por tag (`namespace:tag`); freeforms `…:post`, `…:source`, `…:md5`, `…:site` |
| WebM/MKV | TagLib (Matroska) | SimpleTags `ARTIST`, `URL` (o post), `KEYWORDS` (as tags `namespace:tag`, separadas por vírgula, como o Matroska define) |
| JPEG, PNG, WebP, TIFF | Exiv2 (XMP) | `dc:subject` (as tags `namespace:tag`), `lr:hierarchicalSubject` (`namespace\|tag`: o digiKam e o Lightroom mostram em árvore), `dc:creator` (os criadores), `dc:source` (o post) |
| GIF | gravador próprio | o mesmo pacote XMP, gerado pelo Exiv2 (`XmpParser::encode`), embutido na extensão de aplicação `XMP DataXMP` que a especificação do XMP define para o GIF, antes do byte final `0x3B` |
| AVIF, HEIF, JXL | `<arquivo>.xmp` ao lado | nenhuma biblioteca grava dentro deles; o sidecar `.xmp` é o padrão do digiKam e do darktable |

**O `.json` do gallery-dl:** cache temporário (escolha do usuário), não um arquivo guardado ao lado do download.

## Como as tags são organizadas

Do `.json` do gallery-dl (testado com o safebooru, motor gelbooru v0.2; `-o tags=true` separa as tags por tipo):

| Campo | Namespace |
|---|---|
| `tags_artist` | `creator:` |
| `tags_copyright` | `series:` |
| `tags_character` | `character:` |
| `tags_metadata` | `meta:` |
| `tags_general` (e o que sobrar de `tags`) | sem namespace |
| `rating` | `rating:` (`safe`, `sensitive`, `questionable`, `explicit`; `g`, `s`, `general` e `safe` viram `safe`, escolha do usuário em 2026-11-25) |

Fora das tags: `category` (o site), `id`, o link do post, `source`, `md5`, `file_url`. Os nomes ficam como o booru os escreve (`blue_sky`), sem trocar `_` por espaço: é o que o Hydrus e o próprio booru buscam.

## O fluxo

1. **O pedido:** o contrato ganha `post?: AppPost` em `POST /v1/download`, e o intent os extras `POST_URL`, `POST_SITE` e `POST_ID` (o gatilho explícito, seção dos acréscimos). Sem `post`, nada muda.
2. **Já baixado?** O `DownloadManager` procura o link do post no `MediaDb`; se o post já está lá, a lista mostra isso e nada é baixado.
3. **O gallery-dl** (um terceiro caminho do `DownloadManager`, ao lado do `fetch` do yt-dlp e do `fetchCurl`): `python -m gallery_dl -o tags=true --write-metadata -D <cache>/<run> <post>`, numa thread de trabalho, cancelável como o yt-dlp. O progresso é indeterminado (o gallery-dl não imprime porcentagem como o yt-dlp).
4. **A importação** (na mesma thread): lê o `.json` (reflect-cpp, `rfl::DefaultIfMissing`), monta as tags, calcula o **SHA-256 do arquivo como ele veio** (o hash do Hydrus; o `md5` do booru é o do mesmo conteúdo), grava as tags no arquivo (tabela acima), relê para conferir, e move o arquivo para a pasta de vídeos ou de imagens, com o nome seguro de hoje (`storageSafeName`).
5. **O banco:** `media` (o caminho, `origin` = o link do post, o SHA-256, o md5), `tags (name, type)` com o namespace em `type`, `media_tags`. Os fatos do arquivo vão para `files`, como os das varreduras.
6. **O cache:** a pasta `<cache>/<run>` e o `.json` saem depois da importação; o que sobrou de uma execução morta sai no próximo início.
7. **Depois:** `saved(file, reduce)` como hoje; a conversão do `ReduceManager` copia as tags do original para o convertido e atualiza o caminho no banco.

Uma falha do gallery-dl (site que ele não entende, rede, Python) segue para o caminho de hoje com o link do arquivo; a lista mostra que o arquivo veio sem tags.

## Testes (Qt Test, na nuvem)

- `tst_posttags`: do `.json` (fixtures de safebooru, rule34, gelbooru) para as tags com namespace.
- `tst_tagwriter`: para cada formato, uma fixture pequena (MP4, WebM, JPEG, PNG, WebP, TIFF, GIF, AVIF): grava, relê, confere tags e que o conteúdo (frames/pixels) não mudou; um arquivo corrompido não é estragado mais.
- `tst_mediadb`: posts, tags e a busca de um post já baixado.
- `tst_downloadmanager`: o caminho do gallery-dl com um executor falso (sucesso, falha → caminho de hoje, cancelamento, post já baixado).
- O job `protocol` (TypeScript): o campo `post` validado.
- O `tests/vcpkg.json` ganha `taglib` e `exiv2`.

## Acréscimos do usuário na aprovação (2026-11-25)

1. **Um gatilho explícito no script, para o app não adivinhar.** O Image Board Helper marca o download como de um post (`src/post/app.ts`, que hoje manda `{url, referer, title, reduce}` e o intent com `MODE` e `TITLE`). O contrato ganha `post?: AppPost` no `POST /v1/download`, com `AppPost = { url: string, site: string, id: string }` (`url` = `modal.link`, a página do post; `site` = o host, `SITE`; `id` = `postId(modal.link)`), e o intent ganha os extras `S.com.example.qtmediaplayer.extra.POST_URL`, `…POST_SITE` e `…POST_ID`. **Só um download com `post` vai pelo gallery-dl**; o app nunca deduz isso do link do arquivo nem do título. Os dois repositórios mudam juntos (o `types/qtmediaplayer.d.ts` do script, a cópia `src/ts/contract.d.ts` aqui, o `bridge.mts` e os testes do job `protocol`), e o script sobe de versão (minor).
2. **Voltar à página do post.** O link do post fica guardado (`media_urls`, e no `downloads.json` da entrada) e aparece como **"Open post page"** ("Abrir página do post") no menu do item da lista de downloads e no menu do arquivo (`FileActions`) de todo arquivo que tem um post no `MediaDb`; abre no navegador (`QDesktopServices::openUrl`, no Android o navegador padrão). Teste pela tela: o item do menu aparece só quando há post, e o toque abre o link certo.
3. **Preencher os metadados que faltam pelo id do título.** Os downloads do rule34 (e dos outros boorus do script) têm o título `<site> <id>` (`rule34 1234567`, montado pelo script). Quando um download marcado tem `site` e `id` mas não tem `url`, o app monta a página do post (motor gelbooru v0.2: `https://<site>/index.php?page=post&s=view&id=<id>`). E para os downloads **antigos** da lista, feitos antes deste trabalho, cujo título tem esse formato e cujo arquivo não tem tags no banco, a lista oferece **"Fill in tags"** ("Preencher tags"): o gallery-dl roda só para os metadados (`--no-download --write-metadata`), e as tags vão para o arquivo e para o banco como num download novo. Esse é o único lugar em que o título é lido, e só a pedido do usuário.

4. **A chave da API do rule34 e o cookie de login** (o usuário, 2026-11-25: "usa a chave da api do rule 34 e o cookie de login vindo do ibh … e também pra colar no menu mesmo"). O gallery-dl usa os dois no rule34 (a API pede `api_key` e `user_id`; o cookie dá o que só a conta logada vê).
   - **Do script:** a chave já fica guardada nele (`GM_getValue('r34ApiKey')`, a linha `&api_key=…&user_id=…`, `src/thumbs/marks.ts`), e vai no `AppPost` como `apiKey?: string`, só pelo servidor (nunca no intent, cujos extras outros apps podem ler). O cookie de login **não dá** para o script ler: o rule34 deixou de expor o `user_id` ao `document.cookie` em 2026-11-14 (`src/post/post.ts`), e o Violentmonkey não tem `GM_cookie`.
   - **Colar no menu:** Configurações → Image Board Helper ganha, por site (o rule34 primeiro), os campos **"API key"** (a mesma linha `&api_key=…&user_id=…`, o mesmo teste de formato do script) e **"Login cookie"** (o cabeçalho `Cookie` como o navegador mostra, `user_id=…; pass_hash=…`), cada um com Colar e Apagar, e uma linha que diz se está salvo ("Key saved", "Cookie saved"). A chave que chega do script substitui a guardada quando muda.
   - **Guardados com cuidado:** num arquivo próprio do app, `boards.json` (pelo `StateFile`, permissão 600, fora do backup), nunca no `downloads.json`, no log nem na linha de comando. Para cada run, o gallery-dl os recebe num `config.json` (`extractor.rule34.api-key`, `user-id`) e num `cookies.txt` (formato Netscape) dentro da pasta do run, com permissão 600, que somem com ela.

5. **O Firefox é a base: o script manda as tags, e o login acontece no app** (o usuário, 2026-11-25, "pode ser 1 e 2", depois de saber que o rule34 põe a página do post atrás do Cloudflare e que a API dele, com a chave, devolve as tags por tipo em `fields=tag_info`).
   - **Caminho principal, sem gallery-dl:** o script já está logado e já passou pelo Cloudflare. Ele manda no `AppPost` as tags por tipo (`tags: { artist, character, copyright, metadata, general }`, listas de nomes), mais `rating`, `md5`, `source` e o link do arquivo. Ele lê as tags da barra lateral da página do post (cada `li` tem a classe `tag-type-<tipo>`) ou, fora da página, pela API com a chave dele (`s=post&id=<id>&fields=tag_info`). O app baixa o arquivo como hoje (yt-dlp ou curl, com o Referer) e então importa: grava as tags no arquivo, registra no banco e não cria nenhum `.json`.
   - **O gallery-dl fica de reserva:** um `post` sem `tags` (um script antigo, uma página sem a barra lateral), o "Fill in tags" e um link de post colado no app. No rule34, se ele bater no Cloudflare (`ChallengeError`), roda sem `tags=true` e o app pede o `tag_info` pela API, uma requisição por post.
   - **Login pelo app (Qt WebView):** Configurações → Image Board Helper ganha "Log in to rule34". O botão abre o site num `WebView` do Qt, que no Android é o WebView do sistema (o Chromium dele), e você entra uma vez. O lado Kotlin lê os cookies do domínio pelo `CookieManager` do Android (inclusive os `HttpOnly`, que o script não vê, e o `cf_clearance`) e o User-Agent desse WebView, e os guarda no `boards.json`. O gallery-dl recebe os dois (`--cookies`, `-o user-agent=…`), porque o `cf_clearance` só vale com o mesmo User-Agent. Colar o cookie e a chave continua possível, como reserva.
   - **O npm do app** (`src/ts`) entra onde o contrato e o protocolo mudarem, e o script é atualizado na mesma entrega.

## Decisões menores (do Claude, na revisão do design)

- **O arquivo baixado** é todo arquivo que não é `.json` em `<cache>/<run>`; um post com vários arquivos (ugoira, galerias) importa cada um com as mesmas tags.
- **O cache** é `QStandardPaths::CacheLocation`/`gallery-dl/<run>`.
- **Fora do Android** (o build do Termux, o X11 e os testes): um `gallery-dl` no PATH, por `QProcess`, como o yt-dlp hoje (`ytdlp.h`).
- **O banco** passa a `user_version = 2`: `media` ganha `sha256` e `md5`, e uma tabela `media_urls (media, url)` guarda o link do post, o `source` e o `file_url` (o Hydrus guarda as URLs de cada arquivo). A migração da versão 1 só acrescenta.
- **Na lista de downloads**, a linha de detalhe de um download do gallery-dl diz quantas tags vieram ("12 tags") ou "Sem tags" quando caiu no caminho de hoje, com o teste pela tela em `tst_ui_downloads` e as traduções no `.ts`.

## O que fica para quem constrói

- As variáveis de ambiente exatas do Python (as mesmas que o youtubedl-android passa ao yt-dlp) e onde ele extrai o Python (`noBackupFilesDir`, a conferir no código da biblioteca 0.18.1).
- Como o zip do gallery-dl entra no APK (asset ou `assets/` do Gradle) e é extraído (pasta versionada, como o cache do `ThumbService`).
- O modelo de nome do arquivo (`--filename`) e o texto de progresso.
- Escolhas marcadas como do Claude acima: a ferramenta de cada formato, o SHA-256 antes da gravação, o gallery-dl fixado (sem a atualização diária que o yt-dlp tem; ela pode vir depois).
