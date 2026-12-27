# Priorizar downloads

## Pedido

Tudo de 2026-12-27, nas palavras do usuário (ditadas por voz; "trezes" e "treas" são "threads", "Galo" é o gallery-dl, "tambineios" são as miniaturas):

- "dá uma paradinha nessa prancha aí e faz um gerenciador de download que ele funciona igual o construtor de miniatura que ele pega todas as trezes do app joga só para uma coisa aí tipo você trava o app e deixa ele 100% só no download"
- "e não esquece que tem o YouTube download gallerydl que são dois processos separados"
- "não faz dinâmico então é se for um download só do gallery você invoca o Python só do Galo e aí você calcula quanto de memória o app pode gastar e quando tá sobrando para determinar quantos processos vão abrir"
- "porque todas as vezes que eu fiz download foi um dos dois apenas Eu nunca fiz os dois ao mesmo tempo"
- "e aí você descarrega tudo mata as treas descarrega as tambineios da memória e bota tudo no Python que vai baixar lógico até o limite do Android aí tem que ver na documentação do Android 17 Quanto que um app pode gastar"
- "adiciona um botao priorizar downloads e um message box "o app vai ficar inutilizavel até o termino" ok/cancelar"
- "põe o teto de 6 e escreve o desenho"
- "pode, escreve o plano coloca um combo de quantas threads pra download"; onde: "do lado do download e na página de configurações também e já tem um combo pronto na stl"
- "e queria na stl a biblioteca de criar processos"; para quais: "todos o mesmo pra jsengine e server", e depois "a e b em owl::async::process" (a: o servidor do Image Board Helper e o JS dele; b: o QuickJS do yt-dlp)
- "e nao esquece de compilar o binario das libs com o make", corrigido logo depois: "eu quis dizer as bibliotecas [em Python] porque elas têm um [makefile]"
- "faz o action do github com compilar primeira a libs e depois o app"; e "o vkl tambem"; e "configuro ccache para ele não recomprar [recompilar] todas as vezes"

Antes disso, em 2026-12-22, o mesmo usuário baixou o limite normal de 4 para 2 downloads mais 2 leituras de post: "divide 2 threads para download, 2 threads para identificar o arquivo ... são 4 threads para download que trava o celular" (`DownloadManager::kMaxRunning`).

## O que é

Um modo que esvazia a fila de downloads o mais rápido que o celular aguenta, como o "Criar cache de thumbnails" (`ThumbCache`) faz com as miniaturas. Ao entrar no modo, o app solta tudo o que não é download e para de servir para outra coisa até o fim. Nele, o número de Pythons abertos ao mesmo tempo não é fixo: depende da memória livre, com um teto de 6.

**Para que serve:** uma fila grande, quase sempre de um tipo só (posts das boards pelo gallery-dl, ou vídeos pelo yt-dlp), que no ritmo normal de 2 por vez leva tempo demais.

**Onde está o ganho:**
- **Nas boards,** o Python é a leitura do post (o gallery-dl acha o link do arquivo, o md5 e as tags); o arquivo em si vem pela libcurl, sem Python. Abrir vários Pythons de uma vez acelera muito, porque quase todo o tempo de um post vai em abrir o Python.
- **No YouTube,** cada download é um yt-dlp inteiro, e a internet se divide entre eles. Passar de 2 ou 3 de uma vez acelera pouco, mas o modo serve do mesmo jeito.

## Objetivos, não objetivos, antiobjetivos

**Objetivos**
- Um botão "Priorizar downloads" na aba Downloads, com confirmação.
- Durante o modo: a memória do app vai quase toda para os Pythons, e o número deles segue a memória livre, até 6.
- Continuar fora da tela, como hoje.
- Nada se perde: nenhum download começado morre por causa do modo, e um arquivo parcial continua de onde estava.

**Não objetivos**
- Mudar as leituras de post do modo normal: continuam 2 por vez (`kMaxIdentifying`). O número de downloads passa a ser do usuário (veja "O combo").
- Um teto por site. Uma página inteira de posts vem do mesmo site, e um teto travaria tudo nele. Só uma recusa por excesso reduz as conexões a um site (veja "Sites que recusam").
- Guardar o modo entre execuções: se o app morrer, a próxima execução segue a fila no ritmo normal.
- Tratar o limite de memória por processo do Android 17. Ele está desligado neste celular (veja "Restrições").

**Antiobjetivos**: o modo falha, mesmo funcionando, se:
- o celular inteiro travar, que foi o motivo do teto de 6 e da regra de 2026-12-22;
- o Android matar o app por falta de memória;
- um download ou um `.part` se perder;
- o app ficar inutilizável **depois** do modo: ao sair, tudo volta a carregar sob demanda.

## A tela

**O botão.** "Prioritize downloads" (pt-BR: "Priorizar downloads") no cabeçalho da aba Downloads (`qml/ui/drawers/DownloadsView.qml`), ao lado de "Pausar tudo". Ele só aparece quando há algo para baixar: um download esperando, rodando ou pausado.

**A confirmação.** Uma caixa como a do cache de miniaturas, um `DrawModal`:

```
  The app will be unusable until it finishes.
  (O app vai ficar inutilizável até o término.)

              [ Cancel ]   [ OK ]
```

Cancelar não muda nada. OK entra no modo.

**A tela do modo,** que cobre o app enquanto ele roda, como a `ThumbCacheDialog`. O Voltar não a fecha; só o Parar:

```
  Baixando tudo
  12 de 40 · faltam 3 min
  ▓▓▓▓▓▓▓▓░░░░░░░░░░
  gallery-dl: 5 abertos
  2,1 GB livres · ~180 MB por Python
  Pode sair do app: continua.
                          [ Parar ]
```

- **O contador:** os downloads que entraram no modo e quantos já acabaram, bem ou mal. O tempo restante segue o ritmo, como no `ThumbCache::leftMs()`.
- **A linha dos Pythons:** só o tipo que está na fila. Numa fila misturada, os dois tipos.
- **A linha da memória:** a memória livre que a regra usa e o peso medido de um Python. Mostra o que está limitando o modo.
- **No fim:** "Tudo baixado", ou "Baixado, com N falhas" quando algum falhou, e o botão vira Fechar. Depois do Parar, a tela diz "Parado" e mostra Fechar.

## O combo: quantos downloads por vez

O modo normal deixa de ter 2 downloads fixos (`kMaxRunning`): o usuário escolhe de 1 a 6, e o padrão continua 2, o número que ele mesmo pediu em 2026-12-22. A escolha é guardada e vale para o modo normal. As leituras de post continuam 2 por vez, e o Priorizar downloads continua pela memória, até 6.

**O combo é o da owl-stl** (o `SmoothCombo`, e a linha de configuração com ele, o `SettingsCombo`, desde a 0.36.0). O OwlView ainda usa a cópia própria dos controles (o `CLAUDE.md` da owl-stl: "a troca vai num PR próprio"), então os dois arquivos entram na cópia, iguais aos da owl-stl, mudando só os imports (`Config` e `io.qt.filenameprovider` no lugar de `Owl.Controls` e `Owl.Style`) e o `Theme.` para `Config.`. Todos os tipos que eles usam já existem no OwlView (`DrawMenu`, `GlassSurface`, `SettingsOption`, `Icon`, `IconAnim`, `SmallText`, `BodyText`, `CaptionText`).

**Em dois lugares, ligados ao mesmo valor** (`DownloadManager.maxRunning`, que deixa de ser constante):

- **Na aba Downloads,** um `SmoothCombo` no cabeçalho, ao lado de "Pausar tudo" e "Priorizar downloads", com os números de 1 a 6: "2 por vez".
- **Em Configurações > Downloads,** um `SettingsCombo` "Downloads at a time" (pt-BR: "Downloads ao mesmo tempo"), logo abaixo da Qualidade. A linha da Qualidade perde o "Até 2 de uma vez".

Ao subir o número, os downloads que esperavam começam na hora. Ao descer, nenhum é interrompido: os que estão rodando terminam, e o próximo só começa quando o número baixar do novo limite. Durante o Priorizar downloads, o combo some da aba (a tela do modo cobre o app), e o valor escolhido volta a valer no Parar ou no fim.

## A biblioteca de processos: `owl::async::process`

Hoje os dois Pythons abrem pelo lado Java: o gallery-dl pelo `GalleryDl.kt` (`ProcessBuilder`), e o yt-dlp pelo `YoutubeDL.execute` do youtubedl-android. O C++ não sabe o número de nenhum desses processos. A biblioteca de processos muda isso: ela entra na owl-stl e abre os dois Pythons a partir do C++.

**Na owl-stl** (`include/owl/async/process.h` e `src/async/process.cpp`, na biblioteca `owl::owl`, sem Qt, versão 0.43.0):

- **Abre** um programa com argumentos e ambiente, por `posix_spawn` (`posix_spawnp` quando o programa não tem caminho), nunca por `fork`: o processo do app tem dezenas de threads. O `posix_spawn` existe no Android desde a API 28, que é o mínimo do app.
- **Cada processo num grupo próprio** (`POSIX_SPAWN_SETPGROUP`). Os filhos que ele abrir, como o QuickJS do yt-dlp, ficam no mesmo grupo.
- **Lê o stdout e o stderr separados, linha a linha:** uma linha termina em `\r` ou `\n`, como no `StreamProcessExtractor` do youtubedl-android, porque o yt-dlp escreve o progresso com `\r`. As linhas chegam a um callback na thread que espera, e o texto inteiro de cada um fica no resultado.
- **Espera o fim** com `waitpid` só no pid dele. Nada de `waitpid(-1)` nem de handler de `SIGCHLD`: o reaper do `Process` do Java tiraria os filhos de quem ainda os espera.
- **Cancela com `SIGKILL` no grupo inteiro** (`kill(-pgid, SIGKILL)`), de qualquer thread, inclusive antes de o processo existir: o cancelamento fica guardado, como no `GalleryDl.kt`. O `SIGKILL` é o que o gallery-dl já recebe hoje (`destroyForcibly`). O youtubedl-android mandava `SIGTERM` ao yt-dlp e matava os filhos pelo `pstree`; o grupo resolve as duas coisas.
- **Pipes com `O_CLOEXEC`** (`pipe2`), e o stdin é `/dev/null`. Os filhos herdam só os descritores do app abertos sem `O_CLOEXEC`: o bionic não tem um `closefrom` para o `posix_spawn`, e o Qt e o próprio bionic já abrem tudo com `O_CLOEXEC`.
- **A memória** de um processo é a soma de `RssAnon + VmSwap` (do `/proc/<pid>/status`) sobre o grupo dele: o Python mais o QuickJS.
- **Um registro, como o das threads:** cada processo vivo tem um nome (`gallery-dl`, `yt-dlp`) e uma hora de início. Uma função devolve a lista, com a memória de cada um. É dela que o Priorizar lê os pesos, e a ponte de debug pode mostrá-la.
- **Os testes** ficam no OwlView, ao lado dos outros da `owl::async` (`tests/tst_owlasync.cpp`, `tst_owlthread.cpp`): `tests/tst_owlprocess.cpp`, na nuvem.
- **Compilação:** o `build.py` da owl-stl compila o `libowl.a` com ela, no celular e para o Android. O workflow `Build` da owl-stl compila na nuvem. No OwlView, os `.a` recompilam sozinhos no configure (`cmake/ownlibs`), porque o `OWL_STL_COMMIT` muda.

**No OwlView, quem abre o quê:**

- **gallery-dl:** o C++ abre `<nativeLibraryDir>/libpython.so -m gallery_dl <args>`, com o ambiente que o `GalleryDl.kt` monta hoje (`LD_LIBRARY_PATH`, `SSL_CERT_FILE`, `PYTHONHOME`, `HOME`, `TMPDIR` e `PYTHONPATH`, que aponta para o zip). O `GalleryDl.kt` fica só com a cópia do zip e com os caminhos.
- **yt-dlp:** o C++ abre o que o youtubedl-android 0.18.1 abria (conferido no código-fonte dele, o `-sources.jar` do Maven Central):
  - o comando: `<nativeLibraryDir>/libpython.so <noBackupFilesDir>/youtubedl-android/yt-dlp/yt-dlp --no-cache-dir --js-runtimes quickjs:<nativeLibraryDir>/libqjs.so --ffmpeg-location <nativeLibraryDir>/libffmpeg.so <opções do app> <link>`. As opções da biblioteca vêm antes das do app, que o `ytdlp.cpp` passa pelo `addCommands`;
  - o ambiente, por cima do ambiente do app, como o `ProcessBuilder.environment()`:
    - `LD_LIBRARY_PATH`: `<pacotes>/python/usr/lib:<pacotes>/ffmpeg/usr/lib:<pacotes>/aria2c/usr/lib`, em que os pacotes são `<noBackupFilesDir>/youtubedl-android/packages`;
    - `SSL_CERT_FILE`: `<pacotes>/python/usr/etc/tls/cert.pem`;
    - `PATH`: o do app mais `:<nativeLibraryDir>`;
    - `PYTHONHOME` e `HOME`: `<pacotes>/python/usr`;
    - `TMPDIR`: o `cacheDir`.
  - O youtubedl-android continua desempacotando o Python e copiando o yt-dlp (`ytdlp::prepare()`). O `execute` e o `destroyProcessById` saem de uso, e o `YtDlpLines.kt` sai do app.
- **Fora do Android,** a mesma biblioteca abre o yt-dlp do `PATH` no lugar do `QProcess`. Assim o `FakeYtDlp` dos testes passa pelo caminho real.
- **O QuickJS** (a parte "b" do pedido) roda no grupo do yt-dlp. Ele conta no peso e morre junto no Cancelar.

**Os binários em Python continuam vindo dos Makefiles deles,** como desde 2026-12-20 ("Faz o maestro compilar o gallerydl e ytpdl com o make"):

- o yt-dlp, pelo `make lazy-extractors yt-dlp-extra` do Makefile do próprio yt-dlp (`cmake/ytdlp_zipapp.py`). O resultado vai para o `res/raw/ytdlp`, que o youtubedl-android copia para `<noBackupFilesDir>/youtubedl-android/yt-dlp/yt-dlp`;
- o gallery-dl, pelo `android/gallerydl/Makefile` (`cmake/gallerydl_zipapp.py`). O resultado vai para o asset `gallerydl.zip`, que o `GalleryDl.kt` copia.

A biblioteca abre exatamente esses arquivos.

**No GitHub, primeiro as bibliotecas e depois o app** (a owl-stl, a vkl e os dois Pythons). No workflow `Build APK`, a ordem fica:

1. **o configure,** que já compila os `.a` da owl-stl e da vkl (no Android, a `vkg` e a `glesk`) pelo `cmake/ownlibs`. O nome do passo passa a dizer isso: "Configure, and the owl-stl and vkl libraries (.a)";
2. **um passo novo,** "The libraries: yt-dlp and gallery-dl (make)", com `cmake --build --preset "$PRESET" --target ytdlp_zipapp gallerydl_zip`. Hoje os dois saem dos Makefiles no meio do build do APK;
3. **o "Build the APK",** depois de tudo isso.

Assim, uma falha de uma biblioteca aparece no passo dela.

**Sem recompilar a cada execução.** O ccache já cobre os `.a`, porque o preset passa o `ccache` ao `cmake/ownlibs`. O que recompila hoje em toda execução é outra coisa:
- a pasta `build/ownlibs/build-ci` inteira, que começa vazia;
- os dois Makefiles, porque as pastas de trabalho do `ytdlp_zipapp.py` e do `gallerydl_zipapp.py` (`build/build-ci/ytdlp` e `build/build-ci/gallerydl`) se perdem.

As três pastas passam a ficar em cache, no mesmo molde do ccache. Assim, a owl-stl e a vkl só recompilam quando a chave do `key.txt` muda, e os Makefiles só rodam quando o commit do yt-dlp ou do gallery-dl muda.

**Fica para depois, num desenho próprio:** o servidor do Image Board Helper e o `QJSEngine` dele num processo à parte (a parte "a" do pedido). Hoje eles são duas threads do app (`BridgeHost`). Num processo, precisam de um executável próprio, empacotado como `lib*.so` no `nativeLibraryDir`, porque o Android só executa binários de lá.

## Entrar no modo

No OK, nesta ordem:

1. **Entra tudo o que não acabou,** inclusive o que estava pausado: o modo faz um "Retomar tudo". Os que falharam ficam como estão.
2. **O player para e solta o decodificador.** Nenhum vídeo, nenhum som, nenhuma textura de vídeo fica presa. A posição continua salva como sempre; no fim do modo, o player não volta a tocar sozinho.
3. **O resto do app para:**
   - o cache de miniaturas, se estiver rodando (o que foi feito fica);
   - a varredura da biblioteca (`TagScan::stop()`);
   - o trabalho adiantado das miniaturas;
   - o `ReduceManager`, que não começa nenhuma conversão nova. A que estiver em andamento termina.
4. **A memória volta:** o que o `MemoryCare::freeNow()` já faz (os recursos do scene graph, o lixo do QML, o cache de imagens do Qt e as páginas do heap), mais as imagens que o `ThumbService` guarda na memória. O `MemoryCare` registra no log a memória antes e depois.
5. **As threads de download saem da prioridade baixa** (nice 10) e ficam na prioridade normal do app, como as do `ThumbCache`.
6. **A tela do modo cobre o app, e o `DownloadService` continua com a notificação.**

## A regra: quantos Pythons abrem

**Um Python** é uma leitura de post pelo gallery-dl ou um download pelo yt-dlp. Os dois são processos filhos do app (o `libpython.so` do youtubedl-android). Uma transferência pela libcurl e a leitura pela API do rule34 não abrem Python: elas também vão até 6 de uma vez, para o caminho não entupir, mas não entram na conta abaixo.

**O teto:** no máximo **6 Pythons** ao mesmo tempo, somando os dois tipos. São os 8 núcleos do celular menos 2, para o resto do aparelho responder. É uma constante, não uma conta.

**A memória livre:**

```
livre = availMem − threshold − folga
```

- `availMem` e `threshold` vêm do `ActivityManager.MemoryInfo` do Android, que o `DeviceInfo.kt` já lê. O `threshold` é a linha a partir da qual o Android começa a matar processos.
- A **folga** é de 256 MB, para o próprio app e para o resto do celular.

**O peso de um Python:** o maior valor visto da memória do processo (`RssAnon + VmSwap` sobre o grupo dele, pelo registro do `owl::async::process`) nos Pythons daquele tipo que estão rodando no modo. O gallery-dl e o yt-dlp têm pesos separados. A leitura é feita a cada segundo enquanto eles rodam. Enquanto não há medida de um tipo, o primeiro Python dele abre **sozinho**, e o próximo do mesmo tipo só abre depois que esse foi medido. O Python conta como medido quando termina ou depois de 3 s rodando, o que vier primeiro: a memória dele cresce no começo, e a leitura de um post leva poucos segundos.

**Antes de abrir mais um,** o modo confere duas coisas: menos de 6 rodando, e `livre ≥ peso` daquele tipo. Se uma delas falhar, espera e confere de novo quando um terminar, ou a cada 2 s. O `availMem` já desconta os Pythons medidos. Os que ainda não foram medidos (com menos de 3 s) saem da conta pelo peso do tipo deles, para a conta valer um a um.

**A memória acaba no meio,** por exemplo porque outro app pediu: nenhum Python em andamento é morto. O modo só para de abrir novos até sobrar espaço.

**A ordem:** quem chegou primeiro na fila sai primeiro. Numa fila de um tipo só, que é o caso normal, só aquele tipo abre. Numa fila misturada, cada vaga vai para o próximo da fila, com o peso do tipo dele.

## Sites que recusam

Quando um site responde com excesso de pedidos (HTTP 429, ou o desafio do Cloudflare), o pedido volta para a fila, sem contar como falha, e aquele site passa a receber metade das conexões de antes (no mínimo 1) até o fim do modo. Os outros sites não mudam. Na volta ao modo normal, o teto daquele site some.

## Fora da tela

O modo continua pelo `DownloadService` (serviço em primeiro plano do tipo `dataSync`), com o progresso na notificação, como hoje. Com o app fora da tela, a regra da memória vale do mesmo jeito.

O Android 15 e os seguintes limitam um serviço `dataSync` a 6 horas por dia; o `onTimeout` do `DownloadService` já para o serviço. Se isso acontecer no modo, ele termina como num Parar, e a notificação diz por quê.

## Parar e terminar

- **Parar:** nenhum Python novo abre além do ritmo normal (o número do combo). Os que estão rodando terminam o arquivo deles, e nada é morto. As threads voltam para o nice 10. A tela diz "Parado" e mostra Fechar.
- **Terminar:** a fila vazia leva à tela "Tudo baixado", ou "Baixado, com N falhas".
- **Depois de Fechar:** o app volta a carregar sob demanda o que soltou (miniaturas, imagens, listas). A varredura da biblioteca e o adiantamento das miniaturas voltam a funcionar como antes. O cache de miniaturas e as conversões que pararam não recomeçam sozinhos.

## Comando da ponte de debug

`prioritizeDownloads` na `AppCommands`, com `{ "stop": true }` para parar, como o `thumbCache`. Assim um agente dispara e acompanha o modo sem tocar na tela. O estado do modo (quantos Pythons abertos, de cada tipo, a memória livre e os pesos) entra no `state` da ponte.

## Restrições

- **O limite de memória por processo do Android 17 está desligado neste celular** (OPPO CPH2727, Android 17, SDK 37.0, 5,4 GB de RAM). Em 2026-12-27, o `am memory-limiter status` respondeu `disabled`. Por isso a regra usa a memória livre do aparelho, e não um teto por app.
  - Se uma atualização ligar o limite, o Android mata o processo que passar dele. A causa aparece no `ApplicationExitInfo`: `REASON_MEMORY_LIMITER` na 37.2, ou `REASON_OTHER` com `MemoryLimiter:AnonSwap` (skill `android-37`). O modo deve registrar no log uma saída dessas, para a regra ser revista.
  - Os Pythons são processos filhos e podem dividir o cgroup do app. Isso só importa com o limite ligado.
- **A OPPO tem um gerenciador de memória próprio,** que mata apps em segundo plano além do que o Android faz. O serviço em primeiro plano é o que segura o app fora da tela.
- **As regras do repositório** (o `CLAUDE.md` e o `src/CLAUDE.md`) também valem aqui:
  - threads só do `owl::async`, com nome, `Busy` e `heartbeat()`;
  - todo modal é um `DrawModal`;
  - dado partilhado com `owl::core::Mutex` e `OWL_GUARDED_BY`;
  - nada gravado em disco na thread da GUI;
  - QML tipado, e a decisão em C++ (o QML só mostra e repassa);
  - textos em inglês com `qsTr`/`tr` e traduzidos no `i18n/qtmediaplayer_pt_BR.ts`;
  - o lado Android em Kotlin;
  - todo commit que muda o app sobe o patch do `VERSION`.

## Abordagens consideradas

1. **Teto fixo por tipo, sem medir:** até 6 gallery-dl e até 3 yt-dlp, e no máximo 3 conexões por site. Proposta antes do pedido de 2026-12-27 e recusada pelo usuário: "você calcula quanto de memória o app pode gastar e quando tá sobrando para determinar quantos processos vão abrir".
2. **Só a memória decide, sem teto.** É o mais rápido: a memória livre deixaria abrir uns 8 a 10 Pythons. Mas com 4 de uma vez o celular inteiro já travava. Não escolhida.
3. **A memória decide, com um teto de 6 Pythons.** É quase tão rápido quanto a segunda, e o celular continua respondendo. **Escolhida pelo usuário** ("põe o teto de 6").

A conta contra o limite de memória do Android 17, desenhada antes de medir o celular, caiu porque o limite está desligado aqui.

## As threads

O `DownloadManager` cria as threads uma vez só, no construtor: 6 de leitura de post e 6 de download. Cada uma, antes de pegar um trabalho, confere sob o `mutex_` o limite que vale na hora: no modo normal, 2 leituras e o número do combo de downloads; no Priorizar, a regra da memória para os Pythons e até 6 para o resto. Uma thread sem vaga espera no `wake_`, e as que sobram não custam nada além da pilha.

## O que fica para quem implementar

- **Confirmar no celular** que o app lê o `/proc/<pid>/status` dos próprios filhos.
- **Como o player solta o decodificador:** parar o `MediaPlayer` pode não bastar. Confirmar pelo log (o `c2.qti…` some) ou pelo `system/memory` da ponte.
- **Quais memórias do `ThumbService` e de outros lugares podem sair,** e como elas voltam sob demanda.
- **Como a recusa por excesso aparece** no erro do gallery-dl, do yt-dlp e da libcurl (veja o `ytdlp::worthRetrying`).
- **O que entra no log:** cada Python aberto e fechado, com o tipo, o peso e a memória livre naquela hora.

## Ordem e planos

Dois planos, um por repositório, cada um com software testável no fim:

1. **owl-stl:** o `owl::async::process`, na versão 0.43.0, com push, PR e merge pela regra da owl-stl. O teste dele mora no OwlView e só roda na nuvem depois que o commit estiver no GitHub.
2. **OwlView:** o passo das bibliotecas no `Build APK`; subir o `OWL_STL_COMMIT` e o `OWL_STL_VERSION` (de 0.34.0 para 0.43.0, o que traz também o que entrou da 0.35 à 0.42); abrir os dois Pythons pela biblioteca; o combo; o Priorizar downloads.

O servidor do Image Board Helper em processo fica para depois, com desenho próprio.

## Testes

- **A biblioteca** (`tests/tst_owlprocess.cpp`, com `sh` e `sleep` de verdade, fora do Android):
  - as linhas do stdout e do stderr chegam separadas, terminadas em `\n` e em `\r`;
  - o código de saída volta;
  - o cancelamento mata também um neto (um `sh` que abre um `sleep`), e um cancelamento antes do início vale;
  - a memória do grupo é maior que zero enquanto ele roda;
  - o registro lista o processo pelo nome enquanto ele vive, e não depois.
- **O yt-dlp e o gallery-dl pela biblioteca:** os testes que já existem (`tst_downloadmanager`, `tst_gallerydl` e o `FakeYtDlp`) continuam passando, agora pelo caminho novo.

Pela regra do repositório, toda adição é testada no Qt Test, inclusive pela tela, e roda na nuvem. **Teste primeiro:**

- **A regra, como função pura:** recebe o teto, a memória livre, os pesos medidos, os Pythons abertos por tipo e o próximo da fila, e responde se abre. Os casos:
  - o primeiro de um tipo abre sozinho, e o segundo espera a medida;
  - com 6 abertos, nada abre;
  - sem memória, nada abre, e nada é morto;
  - numa fila misturada, a vez segue a ordem da fila, com o peso de cada tipo;
  - depois de uma recusa por excesso, aquele site recebe metade das conexões.
- **O combo:** escolher 4 deixa 4 rodando ao mesmo tempo, e os que esperavam começam; voltar a 1 não interrompe nenhum; o valor volta depois de recriar o `DownloadManager`; os dois combos mostram o mesmo número.
- **Pela tela:**
  - o botão aparece só com algo na fila;
  - um toque abre a confirmação, com o texto;
  - Cancelar não muda nada;
  - OK liga o modo e mostra a tela dele, e o Voltar não a fecha;
  - Parar volta ao normal (o número do combo) e mostra Fechar;
  - a fila vazia mostra "Tudo baixado".
- **Entrar no modo:** a varredura da biblioteca e o cache de miniaturas param, e as threads de download passam para a prioridade normal.
