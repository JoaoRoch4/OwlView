# Downloads em paralelo, pausa, pastas por tipo e imagens pela libcurl — design

2026-11-18. Conversa com o usuário nesta data; aprovado por ele no mesmo dia. Plano: `docs/superpowers/plans/2026-11-18-downloads-paralelos.md`.

## A intenção

Hoje a aba Downloads baixa um link por vez (uma thread só no `DownloadManager`, um yt-dlp por download) e salva tudo em `Download`. O usuário quer até 4 downloads ao mesmo tempo, poder pausar e continuar depois, escolher nas Configurações onde ficam os vídeos e GIFs e onde ficam as imagens, e as imagens baixadas pela libcurl, sem o yt-dlp.

É a primeira de três etapas, na ordem do usuário:

1. **Esta:** paralelo, pausa, pastas, imagens pela libcurl.
2. **Tags:** as tags dos posts num banco SQLite no app, para buscar e filtrar. Os downloads que vêm do Image Board Helper passam a ir pelo gallery-dl (o post e as tags num JSON, padrão ou personalizado), ou por uma reescrita em C++ no app do que o gallery-dl faz nesses sites (a ideia do usuário: a API `dapi` dos boorus Gelbooru devolve o post e as tags). O IBH precisa mandar o link da página do post, não o do arquivo: muda o contrato nos dois repositórios (um campo opcional no `POST /v1/download` não quebra nenhum lado, conferido com a sessão da `script-bridge`). Se for o gallery-dl em Python, ele roda no Python do youtubedl-android, e o plano do `TODO.md` de tirar o youtubedl-android (NewPipeExtractor) precisa ser revisto.
3. **Lote de imagens** do IBH (uma página, os favoritos).

Nesta etapa os arquivos chegam como hoje: o ⬇ App do IBH (que depois ganha posts de imagem e GIF, um por vez), um link colado ou compartilhado.

## Objetivos

1. **Até 4 downloads ao mesmo tempo, fixo**; o resto espera na fila, na ordem de chegada.
2. **Pausar e continuar:** um ⏸ em cada download na fila ou em andamento, um ▶ em cada pausado, e no cabeçalho da aba um "Pausar todos" (pausa os em andamento e os da fila; um download novo depois disso começa normalmente) que vira "Continuar todos" quando há pausados e nenhum ativo. Continuar retoma de onde parou, inclusive depois de fechar o app.
3. **Duas pastas nas Configurações**, seção Downloads: "Vídeos e GIFs" (padrão `Movies` do Android) e "Imagens" (padrão `Pictures`). Tocar numa abre o seletor de pastas padrão do Android.
4. **Imagens pela libcurl:** um link direto para uma imagem (GIF inclusive) é baixado pela libcurl do app, sem o yt-dlp.
5. Os textos que dizem "um por vez" ("Saved in Download, one at a time.") e a notificação passam a refletir o paralelo.

## O que não entra

- Tags, o SQLite, o gallery-dl ou a reescrita dele (etapa 2); o lote de imagens (etapa 3).
- Escolher quantos downloads correm juntos: são 4, fixos.
- Pastas fora da memória interna (cartão SD, provedores de outros apps como o Termux): o app recusa com um aviso, porque grava por caminho.
- Mover os arquivos já baixados quando a pasta muda.

## O que seria um fracasso

- Um download pausado que recomeça do zero ao continuar.
- Dois motores gravando no mesmo download (continuar enquanto a parada do anterior ainda não terminou).
- Um arquivo pela metade na pasta de destino.
- "Limpar concluídos" apagando um pausado.
- O Android matando o app por memória com 4 downloads: cada yt-dlp é um processo Python do youtubedl-android. Se isso aparecer no celular, o número cai; por isso ele fica numa constante só.

## Restrições

- Nada de disco nem `fsync` na thread da GUI (`StateFile`, `src/CLAUDE.md`); copiar um arquivo também não.
- O yt-dlp e a libcurl gravam num caminho, não num `content://`: o seletor devolve `content://com.android.externalstorage.documents/tree/primary%3A<caminho>`, e o app usa `/storage/emulated/0/<caminho>`, o que funciona porque ele tem "Acesso a todos os arquivos".
- No Android 11 em diante o seletor não deixa escolher a raiz de `Download` nem a raiz do armazenamento (subpastas sim). Os padrões (`Movies`, `Pictures`) não dependem disso; quem quiser `Download` de volta escolhe uma subpasta dele.
- Os números salvos de `DownloadManager::Status` não mudam: `Paused` entra no fim do enum.
- A branch `script-bridge` (o servidor do Image Board Helper, de outra sessão) mexe no mesmo `DownloadManager` (`queue()`, `state()`, o `--referer` no laço de tentativas), no `Preferences` e no `SettingsPanel`. Combinado com aquela sessão: o `Paused` aparece como `queued` no protocolo (`jobStatus()` em `scriptbridge.cpp`); quem entrar no `main` por último acrescenta esse `case`. Depois da junção, o `referer` vale também para a libcurl (`CURLOPT_REFERER`).
- Toda adição é testada no Qt Test, inclusive pela tela, e os testes rodam na nuvem (`CLAUDE.md`).
- `downloadmanager`, `ytdlp`, `preferences`, `SettingsPanel.qml` e `DownloadsView.qml` já estão fora dos blocos unity; o `imagefetch.cpp` está num (`cmake/unity.cmake`) e sai dele se for editado.

## Abordagens (a pasta)

1. **Seletor de pastas do Android** (escolhida pelo usuário): o `TreePicker` que o lugar Termux já usa, com a escolha convertida em caminho. Tela do sistema, cria pasta nova, quase nenhum QML novo; só a memória interna.
2. Navegador de arquivos do próprio app num modo "usar esta pasta": visual do app, mas sem criar pasta e com um modo novo no painel.
3. Lista fixa nas Configurações (Download, Movies, Pictures, DCIM): a mais simples, mas não deixa escolher qualquer pasta.

## Como funciona

- **Motores:** cada download tem um motor, escolhido pelo link quando ele entra na lista: um link direto (`linkFileName()`) com extensão de imagem (`mediaKindOf() == kImage`, GIF inclusive) vai pela libcurl; todo o resto (vídeo e áudio diretos, páginas do YouTube e dos outros sites) pelo yt-dlp, como hoje. Os dois seguem as mesmas regras: progresso no mesmo texto ("40% of 2.1 MiB · 1.2 MiB/s · 0:02 left"), parar a pedido (cancelar ou pausar), um `.part` na pasta de trabalho e o arquivo inteiro movido para a pasta de destino só no fim. A fila, a pausa e as pastas são escritas uma vez, fora dos motores; o gallery-dl (ou a reescrita) entra depois como um terceiro motor.
- **libcurl:** grava em `<trabalho>/<nome>.part`; para pela função de progresso (`CURLOPT_XFERINFOFUNCTION` devolvendo "pare"), sem matar nada; continua com `CURLOPT_RESUME_FROM_LARGE` no tamanho do `.part` (um servidor que ignora o `Range` e responde 200 faz o arquivo recomeçar do zero, e não ser corrompido). Os certificados são os do Android, como no `imagefetch` (`useCertificates`). O nome é o do link (`linkFileName()`, os caracteres que o armazenamento recusa trocados, como no `outputTemplate()`); um arquivo com o mesmo nome já na pasta conta como já baixado, como o yt-dlp faz.
- **Paralelo:** 4 threads de trabalho na mesma fila; o `running_` de hoje vira um conjunto de ids, e o destrutor para todos. O `ytdlp::prepare()` já faz uma segunda thread esperar a primeira. Um download só sai da fila quando nenhuma execução anterior dele ainda está terminando.
- **Pausa:** parar o motor como o cancelar, mas manter a pasta de trabalho; o status vira `Paused` e é salvo assim (não volta para a fila ao abrir o app). A pasta de trabalho passa a ter uma chave estável por download, salva no `downloads.json`, no lugar do id, que muda a cada tentativa, e sai do cache (`CacheLocation`, que o Android esvazia quando falta espaço) para os dados do app fora do backup automático (`getNoBackupFilesDir()`; o manifesto não desliga o backup, e um `.part` grande estouraria a cota de 25 MB dele). Continuar põe o download de novo na fila com a mesma chave: o yt-dlp continua o `.part` (o padrão dele, `--continue`; num vídeo HD em duas partes, a que terminou é pulada), a libcurl pede o resto. Cancelar e tirar da lista (inclusive um pausado) apagam a pasta de trabalho; o ↺ de um que falhou reaproveita o que houver nela.
- **`Paused` em cada regra do `DownloadManager`:** hoje várias contas dizem "ativo = `Queued` ou `Running`" e "terminado = o resto". Com o `Paused` são três grupos: ativo (`Queued`, `Running`: liga o serviço e a notificação), pausado (nem ativo, nem terminado) e terminado (`Done`, `Failed`, `Cancelled`: o que "Limpar concluídos" tira e o `hasFinished` conta). Passam por isso `active()`, `hasFinished()`, `clearFinished()`, `cancel()` (um pausado também se cancela), `remove()`, `updateService()`, o `load()` (que só põe na fila os `Queued`) e o `retryable()` do `DownloadsView.qml`.
- **Pastas:** a pasta é escolhida quando o download começa, pela configuração daquele momento: `.gif` e vídeo/áudio vão para "Vídeos e GIFs", outra imagem para "Imagens", um link de página para "Vídeos e GIFs". Uma pasta que não existe mais ou não aceita escrita: o download falha com essa mensagem.
- **Configurações:** as duas pastas ficam no grupo `downloads` do QSettings, ao lado da qualidade, no `DownloadManager` (como a qualidade; o `Preferences` também é mexido pela `script-bridge`), mostradas pelo nome e com o caminho completo na linha de baixo. O seletor volta ao C++ dizendo para qual das duas linhas foi aberto (um extra na ida, a resposta direta na volta, não a busca nas permissões persistidas que o lugar Termux usa), e a permissão que o seletor concede é liberada logo, porque o app grava por caminho e o Android limita quantas um app guarda.
- **Notificação:** "Downloading N links", e no texto quantos estão em andamento e quantos esperam.

## O que fica para quem constrói

Como a resposta do `TreePicker` chega ao C++ (um método nativo chamado da `onActivityResult`, ou outro caminho), os nomes e ícones dos botões de pausa (pares `X.svg`/`X_Dark.svg`), onde mora o código da libcurl (um arquivo novo, com o `useCertificates` do `imagefetch` compartilhado), a forma do teste de 4 em paralelo (um `yt-dlp` falso no PATH, o caminho de fora do Android) e dos testes da libcurl (um servidor HTTP local no teste, com e sem `Range`), e a branch em que o trabalho é feito (não no `main`).
