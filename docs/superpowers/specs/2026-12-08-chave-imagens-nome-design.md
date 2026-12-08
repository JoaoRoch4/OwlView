# A chave do rule34 pelo script, imagens e GIFs pelo ⬇ App, o arquivo pelo id

Desenho curto, 2026-12-08. Toca dois repositórios: este (OwlView) e o
`JoaoRoch4/ImageBoardHelper` (o script). O contrato muda nos dois juntos.

## Por quê

O `AutorTodo.md` pede "baixar fotos e gifs pelo aplicativo através do
gallery-dl com metadata". Hoje três coisas faltam para isso:

- **A chave do rule34 nunca chega ao gallery-dl.** O `BoardLogins` sabe
  guardar a chave (`boards.json`, 600) e o `gallerydl::run()` sabe escrevê-la
  no `-c` do gallery-dl, mas nada liga uma ponta à outra: nada chama
  `setApiKey()` (nem a ponte, nem as Configurações), o `main()` nunca cria o
  `BoardLogins`, e o `DownloadManager` chama o `gallerydl::run()` sem o
  `login` (`downloadmanager.cpp`, nas duas chamadas). Sem a chave, a API do
  rule34 recusa o gallery-dl, e um download sem as tags do script fica sem tags.
- **O ⬇ App só aparece em vídeos** (`modal/media.ts:49` do script, no
  `onloadedmetadata`). O app já baixa imagens (libcurl, o GIF vai com os
  vídeos, as tags gravadas no arquivo), mas o script não oferece o botão.
- **O nome do arquivo** é o do link (o md5, `798f….mp4`) ou o do gallery-dl
  (`rule34_<id>_<md5>.jpg`). O usuário quer só o id: "deixa só o id, aí
  pesquisa pelas tags" (a pesquisa por tags, `2026-12-08-pesquisa-por-tags`,
  acha o arquivo pelas tags gravadas nele e no `MediaDb`).

## Abordagens (escolhidas pelo usuário: 1A e 2A)

1. **Como a chave chega ao app**
   - **A (escolhida): junto com cada download.** Um campo novo `apiKey` no
     `AppPost` do `/v1/download`. A chave chega quando o app vai usá-la, e uma
     chave trocada no script vale no download seguinte. Já estava no plano de
     2026-11-25 (`docs/superpowers/plans/2026-11-25-tags-do-imageboard.md`).
   - B: uma rota `POST /v1/login`, mandada ao salvar a chave no painel. Recusada:
     nessa hora o app costuma estar congelado em segundo plano e o envio se perde.
   - C: só colar nas Configurações do app. Recusada: a mesma chave em dois lugares.
2. **Imagens e GIFs quando o servidor do app não responde**
   - **A (escolhida): só pelo servidor.** O vídeo continua caindo no intent; a
     imagem e o GIF avisam que o app não respondeu. O filtro `http(s)`
     BROWSABLE do manifesto só tem vídeo e áudio (as imagens estão no filtro de
     `content`/`file`).
   - B: os tipos de imagem no filtro `http(s)`. Recusada: o OwlView apareceria
     no "Abrir com" de todo link de imagem do Firefox.

## O desenho

### O contrato (`types/qtmediaplayer.d.ts` do script, cópia byte a byte em `src/ts/contract.d.ts`)

- `AppPost.apiKey?: string`: a linha `&api_key=…&user_id=…` como o script a
  guarda (`apiKey()`, `src/thumbs/marks.ts`), só no `post` do site dono da
  chave (`rule34.xxx`) e só pelo servidor (o intent nunca a leva). O app a
  guarda para o `site` do post e a dá ao gallery-dl. `api` continua 1: o campo
  é opcional.
- O comentário do `AppDownloadRequest.url` passa a dizer que o arquivo pode ser
  uma imagem ou um GIF, sempre o original, nunca a amostra.

### O script (ImageBoardHelper)

- `appDownload` (`src/post/app.ts`) põe o `apiKey` no `post` quando
  `SITE === 'rule34.xxx'` e há chave. A chave vai só no corpo do POST para
  `127.0.0.1`, nunca na URL nem no log.
- O ⬇ App aparece também quando uma imagem ou um GIF carrega no post aberto,
  com `playerButton` e `appBridge` ligados (sem o servidor não há para onde
  mandar). O ▶ Media Player e o ⚡ 1080p continuam só nos vídeos.
- O arquivo mandado é o original (o `rawUrl`, ou o `.gif` da sonda), nunca a
  amostra de 850 px que o post mostra.
- Imagem ou GIF com o servidor fora do ar: um aviso (`flash`, nas duas
  línguas do `I18N`) e nenhum intent. O vídeo segue como hoje.
- Versão 2.4.0, uma entrada no `CHANGELOG.md`, e o `smoke` confere que a chave
  vai só no corpo do pedido ao app e que, com `appBridge` desligado, o ⬇ App não
  aparece numa imagem.

### O app (OwlView)

- **A ponte:** o `bridge.mts` confere o `post.apiKey` (texto, opcional) e o
  passa a `app.setApiKey(site, apiKey)` (novo em `app.d.ts`), que o
  `ScriptBridge` encaminha ao `BoardLogins::setApiKey`. Uma chave que não é
  chave não derruba o download: ele segue, e o log diz só "rule34.xxx: key
  refused" ou "key saved", nunca a chave. `npm run build` em `src/ts` e o
  `dist/bridge.mjs` commitado.
- **A chave até o gallery-dl:** o `main()` cria o `BoardLogins` (o
  `QML_UNCREATABLE("Made by main()")` dele já previa isso), e o
  `DownloadManager` passa `BoardLogins::instance()->loginFor(<host do post>)`
  às duas chamadas do `gallerydl::run()`.
- **O nome `<id>.<ext>`** em todo download de um post, pelos três caminhos: o
  yt-dlp (o vídeo: o `-o` é o nome literal), a libcurl (a imagem e o GIF) e o
  gallery-dl (`importGalleryRun` → `importPost` com `move`). A extensão é a do
  link. Os downloads sem post (links soltos, sites de vídeo) e o `fillTags` (o
  arquivo já é do usuário) não mudam de nome.
- **O mesmo id em dois sites:** um post que o `MediaDb` já tem nem chega a
  baixar (`postByUrl`). Então um `<id>.<ext>` que já está na pasta é de outro
  post, e o novo vai como `<id> (2).<ext>` (o `freePath`). O "já salvo" da
  libcurl (um arquivo de mesmo nome) deixa de valer para um post.
- A versão sobe o patch a cada commit que muda o app.

### O gallery-dl do Termux

- `"filename": "{id}.{extension}"` no `~/.config/gallery-dl/config.json` do
  Termux, para continuar igual ao app. O build do Termux lê o arquivo, mas
  renomeia o que o gallery-dl traz, então nada muda para ele.

## Testes (na nuvem)

- `src/ts/bridge.test.mts`: o `apiKey` chega ao `setApiKey`; uma chave ruim
  não impede o download; a chave não aparece em nenhuma linha de log.
- `tst_scriptbridge`: o `setApiKey` da ponte chega ao `BoardLogins`.
- `tst_downloadmanager`: o post pela libcurl e pelo gallery-dl sai como
  `<id>.<ext>` (o GIF nos vídeos); o mesmo id de outro site vira `<id> (2).<ext>`;
  um download sem post mantém o nome do link.
- Nada muda na tela do app, então nenhum teste de tela novo.

## Fora do escopo

- Colar a chave nas Configurações do app, e uma linha "chave salva" lá.
- O intent para imagens, e um modelo de nome configurável.
- Renomear os arquivos já baixados.
- As chaves de outros sites (o gelbooru também tem `api_key`/`user_id`).
- O `package=com.example.qtmediaplayer` do intent do script (o app antigo).

## O que nunca pode acontecer

- A chave num log, numa URL, no `downloads.json`, numa linha de comando ou num
  cabeçalho CORS.
- Um arquivo do usuário sobrescrito por um post de outro site com o mesmo id.
