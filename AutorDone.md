# AutorDone

O que já foi concluído do `AutorTodo.md`, recortado de lá ao terminar (marcado `[✓]`, com a data e uma nota do que foi feito). Cada item fica na seção em que estava.

## Tarefas

- [✓] Primeira tarefa: cheque se o Qt suporta um SVG colorido; caso não suporte, use o vcpkg para instalar uma biblioteca que suporte.
  *(2026-11-20: suporta, nada a instalar pelo vcpkg.)* O Qt SVG (`Qt6::Svg`, já linkado) renderiza o perfil SVG Tiny 1.2 estático, cores, gradientes e opacidade inclusos, e desde o Qt 6.7 também `mask`, `pattern`, `marker` e filtros (`feGaussianBlur`, `feOffset`, `feFlood`, `feComposite`, `feMerge`, `feColorMatrix`), o que basta para desenhar uma sombra dentro do próprio SVG. Não suporta `clipPath` nem `feDropShadow`. Conferido renderizando com o `QSvgRenderer` um SVG com gradiente, três cores, opacidade e uma sombra por filtro, e os três SVGs de referência do `AutorTodo.md`, todos válidos e sem avisos. O app já usa SVGs coloridos (o `Play_Icon.svg` é um círculo `#9E9E9E` com o triângulo branco). As cores só se perdem quando o QML tinge o ícone: o `Icon.qml` com `tint` (um `MultiEffect` com `colorization`) ou o `icon.color` de um `Button` do Material; o `Icon.qml` sem `tint` e o `CustomButton` desenham as cores do arquivo.

## Bugs

- [✓] Sombra da barra da home: corrigir a sombra errada na esquerda ao puxar (a barra mini parece correta).
  *(2026-11-28: o usuário não a viu mais: "2 não vi mais".)* Nenhuma mudança feita para ela; se voltar, entra de novo no `AutorTodo.md`.

- [✓] as thumbs comprimidas e as raw devem ser preservadas, e não uma substituir a outra
  *(2026-11-28: `bb7ff23`; Tests verde `46176969350`; ainda não conferido no celular.)* Fazer a miniatura num formato apagava a do outro, então ligar e desligar "Compress thumbnails" refazia todas. Agora as duas ficam lado a lado (`src/thumbpages.{h,cpp}`): o app procura primeiro a do formato escolhido, depois a do outro, e grava uma sem apagar a outra. "Redo thumbnails" e o limite de espaço continuam contando e apagando as duas. Teste: `tst_thumbpages`.

- [✓] crie um arquivo de texto com o log do app toda vez que ele for aberto, com nível de severidade
  *(2026-11-28: `3d8ac01`; Tests verde `46176969350`; ainda não conferido no celular.)* Cada abertura grava um `app-<data>-<hora>.log`, uma linha por mensagem (`HH:mm:ss.zzz [WARN] categoria: mensagem`), inclusive as do QML; ficam as 10 aberturas mais novas. No celular, em `Android/data/com.example.qtmediaplayer/files/logs/` do armazenamento (o adb e um computador leem). Uma thread própria grava (nada de disco na thread da tela); o logcat e a ponte de debug continuam recebendo tudo. Teste: `tst_logfile`.

- [✓] menu de contexto sem sombra e modal
  *(2026-11-28: `2d114c3`, `7db3dd4`; Tests verde `46176969350`; ainda não conferido no celular.)* Os menus de contexto ganharam uma classe-mãe própria, `DrawContextMenu`, filha de `DrawWindows`, e uma sombra que aparece (preta a 90 % em 24 dp, caindo 10 dp; antes ela sumia no fundo escuro e sob o vidro). São modais: um toque fora só fecha o menu, sem escurecer a tela. Teste: `tst_draw::theContextMenusShareAParent`.

- [✓] quando abrir um link, abrir um modal perguntando se é para baixar ou assistir, com exceção do IBH
  *(2026-11-28: `0be14bd`; Tests verde `46176969350`; ainda não conferido no celular.)* Um link http(s) aberto de outro app pergunta Assistir, Baixar ou Cancelar (`LinkChoice.qml`); o que o Image Board Helper manda (o intent dele leva o extra `MODE`) não pergunta, e arquivos e `content://` tocam direto. Vale também com o app fechado. Testes: `tst_linkprompt`, `tst_ui_linkchoice` (toca cada botão).

- [✓] !! quando se clica em uma aba nas gavetas, o cursor leva para o último item !!
  *(2026-11-20: `2d59891`, `a3997f0`; teste `f3025d3`; marcado como feito pelo usuário em 2026-11-22.)* A lista da aba nova herdava a rolagem da aba anterior, limitada ao fim quando era mais curta, e o `topScrolled` gravava esse fim como o lugar da aba (o `viewTop` da playlist, o `keepTop` da pasta) antes de o `place()`/`placeTop()` lê-lo. Agora o lugar só é guardado quando um item ou arquivo é aberto dali (`keepPlace()`); sem lugar guardado, a lista abre no topo (a gaveta da playlist ainda vai ao item que toca se ele mudou com ela fechada). Teste: `tst_ui_drawer` (uma playlist de 42 itens rolada e fechada volta ao topo; rolada, com um item tocado e fechada, volta onde estava).

- [✓] !!! O cabeçalho em cima some e não volta mais, nem com o gesto de descer. Os cabeçalhos da janela home, como "Para você", também não respeitam nenhum gesto !!!
  *(2026-11-20: conferido pelo usuário no celular na Home; `ebea5db`.)* O cabeçalho só voltava com um puxão além do topo da lista (`verticalOvershoot < -24`), e um puxão rápido podia nem mover a lista (outro handler pegava o gesto; visto no Xvfb local com o build do Termux). Agora as listas dizem onde estão ao rolar (`scrolled(y)`), e o `IdleHide.follow()` acompanha a direção: subir 32 px desde a última virada traz o cabeçalho e o prende; descer de novo, longe do topo, o solta um segundo depois do dedo. O puxão no topo continua valendo. As gavetas (`FileBrowserPanel`, `PlaylistInfo`) usam a mesma regra desde o commit seguinte. Teste: `tst_ui_idlehide`.
- [✓] Debug APK sem Unity novo.
  *(2026-11-20: os depuráveis já compilam em blocos unity; nada a mudar no build deles.)* Desde o `725d108` (2026-11-20 01:19) o `.debug` e o `.relDbg` compilam em blocos como o app: 27 blocos e nenhum fonte de `src/` sozinho, no celular (`build-debug/`, `build-relwithdebinfo/`) e na nuvem (runs `44690301232` e `44690338420`); o último build sem blocos foi o de debug de 2026-11-19 21:58, anterior a eles. No `./buildApk.py -Aw` das 06:11 os dois não mostraram nenhuma linha `Unity/` só porque estavam em dia (8,5 s e 7,2 s, nada a compilar), enquanto o `build/` recompilou tudo por um configure novo. A causa desse configure: cada pasta de build tinha sido configurada por um caminho diferente para o projeto (`~/projects`, `~/fedora/projects` e o caminho do rootfs, todos symlinks para a mesma pasta), e partir de outro caminho refaz o configure e muda todo comando de compilação. Corrigido no `buildApk.py`, que passa a resolver a raiz do projeto para o caminho real antes do CMake.

- [✓] o Voltar do Android apenas anula a ação atual e não fecha o app direto, só na página home
  *(2026-11-23: `7d6c63f`, `42872e8`, `1070ebe`; ainda não conferido no celular.)* Desde o Qt 6.12, um Voltar que nenhum item aceita manda o app para segundo plano, e o `onClosing` que o `Main.qml` esperava nunca vinha: o Voltar sempre saía. A raiz do `UiMain` agora é um `BackScope`, que guarda o foco e aceita o Voltar enquanto há para onde voltar. O `BackStack` (C++) guarda os lugares desde a Home (a tela por baixo, Home numa aba ou o player, e o painel por cima, gaveta, configurações ou info, com a aba dele), e o Voltar reabre o anterior. Na Home, o Voltar fecha antes a busca, a pasta ou o trilho; com nada aberto, ela é a raiz e o app sai. Os popups pegam o foco, então o Qt os fecha antes.
- [✓] Barra inteira: aumentar o tempo para 2 s.
  *(2026-11-22: `0da7509`; o Tests da nuvem estava rodando no momento da mudança para cá.)* O trilho aberto da Home se recolhe depois de 2 s em vez de 1; o mini continua com os 5 s dele.
- [✓] Gavetas e input: as gavetas puxam a barra atrás delas; a gaveta não bloqueia o input da aba abaixo.
  *(2026-11-20: `19e37a1`; marcado como feito pelo usuário.)* A `MouseArea` das gavetas só barrava eventos de mouse, e as listas e o swipe da Home recebem toque; a Home agora fica desabilitada enquanto uma gaveta ou as configurações a cobrem (`root.overlayOpen`).
- [✓] Abas na gaveta da playlist: as abas não rolam mais horizontalmente. Isso não acontece na gaveta de arquivos.
  *(marcado como feito pelo usuário.)*
- [✓] na barra lateral, usar uma sombra em vez de overlay escuro
  *(2026-11-20: `707f503`.)* O véu sobre o conteúdo saiu; a sombra do trilho (`RailShade.qml`) cresce enquanto ele abre (desfoque de 18 a 32, como uma gaveta) e um toque fora o recolhe. Teste: `tst_ui_homerail`.

## Novo

- [✓] cor e duração de cada linha no script (a saída do buildApk)
  *(2026-11-20: `4a5e897`, depois da hora e duração em toda linha de `439d170`.)* Cada coluna numa cor: a hora em azul, o tempo da execução em magenta, o tempo desde a linha anterior conforme a demora (apagado, amarelo a partir de 1 s, vermelho a partir de 10 s) e o texto pelo tipo (passo em ciano, erro em vermelho, aviso em amarelo, o fim em verde). Só num terminal e nunca com `NO_COLOR`; o arquivo de log continua sem cor.

- [✓] conexão com o adb e o Shizuku ("Faz o app se conectar no ADB, porque o Shizuki não tá funcionando")
  *(0.1.173-beta, 2026-12-25; conferido no emulador do Android 16, falta no celular.)* O app se pareia com a Depuração por Wi-Fi do próprio celular, como um computador faria: Configurações → Permissões → ADB, e o código de 6 dígitos vai numa notificação do OwlView, sem sair da tela do Android. Com isso a ponte de debug traz os relatórios do sistema (memória, travamentos, por que o app fechou) sem o Shizuku, que fica de reserva. Nenhuma biblioteca nova; a chave fica no hardware do celular, só oito comandos de leitura, e o app nunca liga a Depuração por Wi-Fi. O `tools/debug-bridge.sh` e o `tools/lldb.sh` também usam o adb antes do Shizuku. Como funciona: `docs/adb.md`. Teste: `emulator.yml` com `adb=true`.

## Substituir

- [✓] abas na janela de config
  *(2026-11-24: `3f35ed9`, `a85386f`; ainda não conferido no celular.)* As configurações abrem numa janela própria de tela cheia (`TabWindow`), com uma barra de abas no topo (`TextTabs`): Reprodução, Arquivos, Downloads, Conversões, Image Board Helper, Idioma, Aparência e Permissões, uma página por aba. O estado das abas fica em C++, na classe-mãe `Tabs` (`SettingsTabs`), que hoje também serve às abas da gaveta de arquivos (`FileTabs`), ao trilho da Home (`HomeTabs`) e às playlists (`MediaLists`). O Voltar volta à aba anterior das configurações. Testes: `tst_tabs`, `tst_ui_tabwindow`, `tst_ui_icontabs`.
- [✓] todos os emojis por texto ou svg
  *(2026-11-24: `391cdce`; ainda não conferido no celular.)* Nenhum emoji sobrou na interface: todo símbolo que o app escrevia como texto virou um ícone SVG próprio, desenhado no estilo dos ícones do app, que segue a cor do tema (preto no claro). O redesenho dos ícones com a estética Vulkanic Ashes ficou no `TODO.md`.
- [✓] o cabeçalho das gavetas fica em cima, sem ocupar espaço, com sombra
  *(2026-11-20: `1cefc28`.)* A linha do cabeçalho, os lugares ou as abas da playlist e a busca saíram da coluna da gaveta para uma barra de vidro por cima da lista, com a `BarShadow` embaixo, que sobe e sai logo depois do último toque (como a linha do topo da Home). A lista corre por baixo dela e o lugar guardado conta essa margem. Teste: `tst_ui_drawer`.
- [✓] sem overlay que escurece o vídeo quando o controle aparecer. Ambos já possuem sombra própria.
  *(2026-11-20: `955c474`, `9cf5856`.)* O painel flutuante perdeu o véu e projeta uma sombra (`ControlsSurface.qml`), mais estreito, mais alto e com bordas arredondadas; a barra fixa manteve o véu, a pedido do usuário naquele dia ("deixa o véu nos controles fixos"). Teste: `tst_ui_controlssurface`.

## Pedidos de 2026-11-28, feitos no chat

- [✓] organiza os textos em hierarquia de classes do Draw
  *(2026-11-29: `781dcf7` (a árvore), `772367e` (as curvas), `2e97ec3` e `e4727a2` (a migração); Tests verde `46230249784`, Build APK `46230249724` (qmllint: 0 a corrigir) e X11 `46230249924`; ainda não conferido no celular.)* O estilo de um texto vem de uma árvore C++, a `DrawText`, filha de `Draw` (`src/drawtext.h`), e os números dela de uma classe só de `constexpr`, a `TextValues` (`src/textvalues.h`), com uma tabela escura e uma clara: a troca de tema só redesenha o texto. São 36 tipos, um para cada combinação que o QML escrevia à mão (tamanho, peso, maiúsculas, espaçamento, família, algarismos tabulares, cor, se fica sobre imagem), e cinco cores de estado (`strongColor`, `quietColor`, `dimColor`, `errorColor`, `highlightColor`). Os 117 textos do QML passam o tipo (`font: SmallText.font; color: SmallText.color`), conferidos um por um contra o QML de antes: nada mudou na tela. Ficaram de fora sete, de propósito: os menus cujo tamanho já vem do C++ (`AspectMenu`, `ItemActions`), as letras com contorno do `ExtBadge` e o nome do `HomeTile`. Todo texto é vetorial (`Text.CurveRendering`). O 0.0.5 não compilou (o tipo `TimeText` repetia o nome do formatador de tempos); o 0.0.6 o trocou por `ClockText`. Testes: `tst_drawtext`, `tst_ui_drawtext` (uma seção e uma configuração do app pegam os tipos e redesenham no tema claro, e o nome dentro de um botão mantém o peso dele). Detalhes: `docs/design.md`, seção Textos.
- [✓] OwlView 0.0.1 ("aí deixa OwlView 0.0.1", "faz em Kotlin"; e, perguntado se era o pacote, o Gradle ou o Java: "Os dois")
  *(2026-11-28: `37d1db6`, no `main` em `aab9a64`; Build APK verde nas três variantes (`46198070067`, `46198113627`, `46198120545`), Tests `46198070102` e X11 `46198070114`; instalados pelo `-Ag`; ainda não conferido no celular.)* O app instalado é `com.rocha.owlview` 0.0.1 (versionCode 1, chave de release), com `com.rocha.owlview.debug` ("OwlView (debug)") e `com.rocha.owlview.reldebug` ("OwlView (reldebug)"), ao lado do app antigo, que continua com as playlists e é feito pela branch `legacy`. Só o `applicationId` mudou: as classes e os nomes JNI continuam em `com.example.qtmediaplayer`. O `android/build.gradle.kts` e os nove arquivos Java são Kotlin; nos três APKs, os 41 métodos e campos que o C++ chama ou registra estão no dex com a assinatura certa. A organização passou a `Rocha` (a mudança do Emacs no `src/main.cpp`). O Image Board Helper continua mandando ao app antigo até o OwlView ser conferido (`TODO.md`).
- [✓] AppBase e QtObj ("cria uma classe chamada AppBase vazia, de onde todas herdam", depois "faça uma subclasse QtObj que herda de AppBase, agora sem herança, e QObject")
  *(2026-11-28: `944be7a`, `65f3750`, `bf5fdd1`; Tests verde `46195017246`, do `37d1db6`, que os contém.)* `AppBase` (`src/appbase.h`) é C++ puro, vazia, sem base e sem função virtual; `QtObj` (`src/qtobj.{h,cpp}`) é `QObject` e `AppBase`. Toda classe com o modelo de objetos do Qt herda `QtObj`, e toda de C++ puro herda `AppBase`; ficam de fora as que já têm outra base do Qt, as `struct` e o `src/reduce/`. O Tests da 0.0.93 falhou por um erro do Claude (o `qtobj.h` herdava dele mesmo), corrigido na 0.0.94; o da 0.0.95 falhou só no `TestDownloadManager::fourRunAtOnce`, que passou na execução seguinte (`TODO.md`).

## Pedidos de 2026-12-03, feitos no chat

- [✓] remova a pasta build-interactive no gh, depois crie o gh do maestro
  *(2026-12-03: `ba8c1a6`.)* O `buildInteractive/` saiu do repositório e das referências (`CLAUDE.md`, `docs/AGENTS-QUICKSTART.md`, `docs/file-index.md`, `TODO.md`); o maestro foi para `JoaoRoch4/maestro-build` (público, o histórico conferido sem segredos), com o workflow `maestro` verde no primeiro push.
- [✓] conserte o build sem caminho literal e o gh no termux
  *(2026-12-03: `469656d`; Build APK verde `47172022429`.)* O `cmake/format.py` formata só o que o git lista e ainda está no disco (um arquivo rastreado apagado aqui quebrava o build), com teste; o `-g` roda o `gh` dos dois lados (o Termux tem o dele, com login).
- [✓] usa o Python do uv, que é só `python`; instala o pyright e o nuitka pelo upip nos dois venvs ("esquece o pyinstaller")
  *(2026-12-03: `469656d`.)* O `.venv` da raiz é o 3.15 do uv (pyright, Nuitka; o PyInstaller também, só ali); o `buildapk/.venv` do ELF é o 3.15 do Termux, com o pip do próprio venv (o uv recusa lá as rodas que o Nuitka compila). O Termux nativo é reconhecido pela falta do `/etc/os-release`: o Python do uv no container se fazia passar por ele. O ELF foi recompilado e passou no teste dele, que agora verifica o C++ com o `clang-check` 22 (desde 2026-11-29 o 21 do Termux não lia o PCH dos presets android: o `-C`, o `-k` e o `--ast` falhavam).
- [✓] cria outro venv chamado uqtvnv com as ferramentas de Qt, QML, PySide, clang e LLVM pelo upip
  *(2026-12-03: fora do git.)* `uqtvnv/`, no 3.15 do uv: PySide6 6.12.1 (com o `pyside6-qmllint` e o `pyside6-qmlls` 6.12.1), aqtinstall, clang-format e clang-tidy 22.1.8, clangd 22.1.1, as bindings `clang` (acham a `libclang` 22 do Fedora sozinhas), llvmlite e lit.
- [✓] atualiza o buildmcp
  *(2026-12-03: `469656d`.)* Roda no 3.15 do uv (`requires-python >=3.15`), valida as opções do `buildApk.py` com esse mesmo Python, e o lock subiu; os 27 testes e o de fumaça passam.
- [✓] continue os namespaces no OwlView, a parte do pacote Kotlin ("Os dois": primeiro o pacote Kotlin e o Gradle, depois os namespaces C++, cada um na sua branch)
  *(2026-12-03: `2019840`, na branch `kotlin-package`, ainda fora do `main`; Build APK verde `47237601544`; ainda não conferido no celular.)* As classes Kotlin, o namespace do Gradle (`R`, `BuildConfig`) e os nomes JNI passaram de `com.example.qtmediaplayer`, o do demo, a `com.rocha.owlview` (0.0.11): o `OWL_JAVA_PACKAGE` e o `OWL_JNI_PACKAGE` do `addresses.h`, que o manifesto, o C++ e o maestro seguem, e os fontes em `android/src/com/rocha/owlview/`. As categorias do menu de compartilhar foram junto; o extra `MODE` do Image Board Helper ficou, porque é o contrato do script. O configure apaga de `<build>/android-build/src` os `.kt` que saíram do `android/src` (o `androiddeployqt` só copia, e as cópias do pacote antigo quebrariam o primeiro build local). No APK da nuvem, as 39 classes do app têm os mesmos membros que no `main`, com o pacote trocado (só a numeração de dois lambdas sintéticos do R8 mudou); os 36 métodos que o C++ chama estão lá, estáticos; o manifesto e o `shortcuts.xml` compilados só citam o pacote novo. O que falta conferir no celular está no `TODO.md`.
- [✓] uma pasta build onde todos os build-* ficam, e o build comum vira build-no-op ("não esqueça da nuvem, que ainda vai ficar na pasta build")
  *(2026-12-05: na branch `claude/project-thread-61g10y`, ainda fora do `main`; ainda não conferido no celular.)* Toda pasta de build fica em `build/`: `build/build-no-op` é a do dia a dia (presets `android` e `pc-android`), e as outras são `build/build-max`, `build/build-debug`, `build/build-relwithdebinfo`, os `build/build-termux*`, os `build/build-cloud*` do `--cloud` e o `build/build-tests`; na nuvem, `build/build-ci` e `build/build-linux-ci` (os workflows, os caches `builddir-*`, os artifacts, o qmllint e o tidy). O primeiro `./buildApk.py` move as pastas do layout antigo para dentro de `build/`, com a `unitybuild/` e o cache do ThinLTO, e cada uma reconfigura no build seguinte (`buildapk/layout.py`). O `.clangd`, o `gradle.properties` do Android Studio, o `run-termux.sh`, o `qml-preview.sh`, o buildmcp e o codeindex seguem o caminho novo. Teste: `buildapk/tests/test_layout.py`.
- [✓] uma pasta ready-apk para os APKs assinados
  *(2026-12-05: na mesma branch; ainda não conferido no celular.)* Todo APK que o `buildApk.py` assina (local e `--cloud`; o app, o `.debug` e o `.reldebug`) é copiado para `ready-apk/<pacote>-<versão>.apk`, ignorada pelo git (`buildapk/readyapk.py`). A versão é a do `VERSION`; num APK da nuvem, a do commit que ela compilou. Nada apaga os antigos.

## Agora

- [✓] Gerar memória sobre o maestro e deprecar o `buildApk.py`.
  *(2026-12-05.)* O `buildApk.py`, o pacote `buildapk/`, o `deploy.sh` e o ELF `buildApk-termux` saíram do OwlView para `~/projects/archive/Legacy/` (o usuário: "Coloca na pasta Legacy. Dentro de archive"), congelados. O build agora é o maestro, com as mesmas letras. Os agentes o chamam com `native maestro B -<letras>`, sempre com a linha inteira, porque o `native` não repassa o que se digita e o menu travaria. Para isso funcionar, o `~/.profile` do Termux põe o `~/.local/bin` dele no fim do PATH dos jobs nativos. O `CLAUDE.md` do OwlView, o do maestro (que agora é a referência), o do hub, as skills e o `TODO.md` dizem isso. O MCP `owlview-build` perdeu o `local_build` e o `local_build_stop`, que chamavam o `./buildApk.py`; o `local_build_status` lê os logs do maestro, que têm os mesmos nomes. A parte "aprimorar o maestro" continua no `AutorTodo.md`.

## Continuar

- [✓] build em C++, e aposentar o .py quando estiver pronto
  *(2026-12-05: o port é o maestro, `JoaoRoch4/maestro-build`, todo em C++ desde 2026-12-05; o `.py` foi para `~/projects/archive/Legacy/`, como no item acima.)*

## Pedidos de 2026-12-03, feitos no chat (o resto)

- [✓] `buildApk-proot`: deprecado (o usuário, 2026-12-05: "o maestro supostamente faz"). Saiu também do `TODO.md`, com o `upip` no Termux.

## Pedidos de 2026-12-22, feitos no chat

- [✓] Um botão que exporta o log para um arquivo, e o log captura o logcat do Android.
  *(0.1.83-beta; falta conferir no celular.)* Exportar grava `Download/OwlView-log-<data>.txt`, com a execução inteira e o que o Android guardou do app. O `logcat` do app entra ao vivo no log (Configurações → Log).
- [✓] A janela de log e a de info lentas; "cria uma thread logo quando você abre um modal e quando você fecha ela é destruída".
  *(0.1.83-beta; falta conferir no celular.)* Ler, gravar e contar saem para a thread do modal (`ModalThread`). A lentidão maior era o desenho: o texto feito como curvas e o vidro refeito a cada quadro.
- [✓] "Cria uma classe filha de draw, chamada modal, que ela vai ser a base para todos os modais do programa."
  *(0.1.83-beta.)* `DrawModal`: enquanto um modal está aberto, nada atrás recebe toque (`docs/design.md`, `tst_ui_modal`).
- [✓] O ciclo de vida das threads investigado, e um watchdog.
  *(0.1.83-beta, owl-stl 0.23.0.)* Todas as threads são `owl::async::thread<T>`, com RAII, `ask_to_die()`, `heartbeat()` e o nome terminado em `-owl`. A revisão achou um erro de verdade, na janela de info: `docs/threads.md`.

## Pedidos de 2026-12-23, feitos no chat

- [✓] "cria a libsounds.a e toca ao avançar na navegação"; "Usa o libopus no vcpkg"; "Esse para um clique"; "Esse pra voltar"; "Equaliza os soms pelo app"; "faz a intensidade do app ser a mesma do android"; "Sem barra proprio"; "faz o maestro B chamar o maestro sounds e empacotar no app"; "cria várias pastas para várias situações para colocar um som"; "Coloca os soms na própria thread".
  *(0.1.103-beta; falta conferir no celular.)* O som do juniorsoundays (Pixabay) fica em Opus dentro da `libsounds.a`, decodificado pelo libopus do vcpkg, e toca a cada passo à frente (aba, pasta, gaveta, player); a cada passo de volta toca o do Arnav Geddada. O clique, do DenielCZ, toca em todo botão que não leva a outro lugar. O app leva os três ao mesmo volume. A intensidade de tudo é a do volume de mídia do Android; a barra de volume do player saiu. Liga e desliga em Configurações → Aparência → Sons. Há uma pasta para cada uma de 11 situações (`src/presentation/sounds/README.md`); só avançar, voltar e o clique já têm som. Um áudio novo numa pasta vira `.opus` e entra no app no `maestro B` seguinte (o passo `sounds` do maestro). Os sons são decodificados e tocados numa thread só deles. Como funciona: `docs/voltar.md`.
- [✓] "Tira esses controles do meio"
  *(0.1.104-beta; falta conferir no celular.)* O anterior, o play e o próximo redondos, no meio do vídeo, saíram. Ficam os da barra de baixo, e os toques no vídeo continuam os mesmos.
- [✓] "Refaz o menu da barra seguindo a estética do app e configs"
  *(0.1.106-beta; falta conferir no celular.)* A barra do player é o vidro do app (o `DrawControls`), com o fio de luz das Configurações no topo e sem desfoque, que redesenharia o vídeo a cada quadro. O play, o pause, o anterior e o próximo são os desenhos que o usuário mandou, refeitos no código; os outros ícones são de uma família só, e o que está ligado ganha o círculo dos outros botões do app. A velocidade abre num menu de vidro com as linhas das Configurações (`RateMenu`), em duas colunas com o celular deitado. O tempo total não é mais cortado ao lado do recorte da câmera.
- [✓] "Azul e roxo e faz deitado tambem" (a parte já tocada do progresso)
  *(0.1.111-beta; falta conferir no celular.)* O cinza da parte já tocada virou um degradê do azul ao roxo dos ícones da barra, com o celular em pé e deitado. O resto da barra e a transparência das Configurações continuam como eram.
- [✓] "Deixa como um tema" (a Vice City) e "Ai tambem um tema monocromatico preto e branco e cinza"
  *(0.1.112-beta; falta conferir no celular.)* Em Configurações → Aparência → Tema há mais dois. Vice City é o escuro com o progresso e os fios de luz em azul, roxo e rosa, brilhando em volta. Monocromático é o escuro sem cor nenhuma, com os ícones em cinza; só erros e avisos continuam coloridos. O escuro comum fica com o azul e roxo. Cada tema novo é uma tabela curta de cores (`colors.cpp`).
- [✓] "Esse pra gaveta de arquivos" (o SVG de uma gaveta de arquivo)
  *(0.1.107-beta; falta conferir no celular.)* O botão da barra do player que abre os arquivos deixou de ser o ☰: é a gaveta com o puxador e as pastas atrás, refeita no código com menos linhas, para se ler no tamanho do botão, nas cores do usuário. O item "Files" da Home tem o mesmo desenho num traço só, na cor dos outros itens do trilho.
- [✓] "Para as playlists" (o SVG de um quadro azul em três colunas)
  *(0.1.108-beta; falta conferir no celular.)* O desenho, refeito no código, está no botão da playlist na barra do player e na contagem de cada playlist da Home, nas cores do usuário; a aba Playlists da Home tem o mesmo desenho num traço só, na cor das outras abas. O item "Playlist" do trilho, que abre a gaveta, continua com a lista, para não haver dois itens iguais.
- [✓] "Deixa transparente e no estilo" (os dois zips com ícones de tipo de arquivo)
  *(0.1.110-beta; falta conferir no celular.)* Um arquivo sem miniatura mostra uma folha sem fundo, nas duas cores do app, com o desenho do tipo dele: vídeo, filme (WMV e MPEG), cone (MKV), música, onda (WAV), foto, PNG, GIF, RAW, SVG, TIFF e ícone. Quem escolhe é o `FileIcons` (C++), pela extensão e depois pelo tipo. Vale também para os cartões da Home.
- [✓] "E os outros gurda pra depois no codigo do app"
  Os 22 tipos que o app não lista (TXT, ZIP, HTML, PSD…) estão no mesmo estilo em `qml/ui/icons/types/later/`, fora do APK até serem usados. O EPS é o mesmo desenho do SVG (`vector.svg`).
- [✓] "Escreve o nome da extensão topo assim" e "tira o nome da extensão do app na thumb"
  *(0.1.110-beta; falta conferir no celular.)* A folha tem uma etiqueta no alto, saindo para a esquerda, com a extensão do próprio arquivo (o `FileIcon.qml` a escreve, então vale para qualquer uma, e as guardadas a ganham quando forem usadas). As letras grandes sobre as miniaturas das gavetas e o "MP4" dos cartões da Home saíram; fica a duração.
- [✓] "faz a troca de cor dos ícones agora"
  *(0.1.113-beta; falta conferir no celular.)* O app agora lê o SVG de cada ícone e troca as cores pelas do tema antes de desenhar (`Icons`, em C++). Acabaram as cópias `_Dark.svg` e o filtro cinza na GPU: é um arquivo por ícone, e qualquer tema novo pinta todos com duas linhas na tabela de cores dele. O claro, o escuro, o Vice City e o Monocromático ficam como eram. Como funciona: `docs/design.md`.
- [✓] "corrige o preview não aparecendo em av1" e "para outros celulares, se eles suportarem, é para usar o hardware no AV1"
  *(0.1.113-beta; falta conferir no celular.)* A bolha da barra de progresso e as cenas de um vídeo segurado pediam o quadro só ao Android, e desistiam quando ele não dava nenhum, o que explica o AV1; só a miniatura da lista tentava depois no processador. Agora o app pergunta ao Android se há um decodificador de AV1 em hardware: havendo, usa; não havendo, ou se ele não der o quadro, decodifica no processador (dav1d), na thread que cada prévia já tem. Vale para arquivos do celular, não para links. O teste é o `tst_softframes`.
- [✓] "corrige o roteiro das fotos do README" e "otimiza a compilação da nuvem (…) deixa igual como era antes, que era bem mais rápido"
  O Build APK, o Tests, o X11 e o tidy saíram do container do Fedora e voltaram ao Ubuntu do GitHub, com os pacotes do apt e o Qt em cache; antes cada execução baixava os do Fedora de novo. O Android Studio, que o Build APK baixava sem usar, também saiu. O roteiro das fotos parava por falta de um encoder de MP3 no FFmpeg da nuvem: ele usa o do Ubuntu, que tem, e, se um dia faltar, grava M4A.
- [✓] "Atualiza o Python e o Java 27 também"
  Na nuvem, o Gradle roda no Java 27 e os scripts no Python 3.15. No celular ficam o Java 25 e o Python 3.14, os mais novos que o Termux tem; por isso "atualizar para o JDK 27" continua aberto no `AutorTodo.md`.
- [✓] (o SVG das duas setas, azul e roxo)
  *(0.1.114-beta; falta conferir no celular.)* O desenho, refeito no código, é o do botão de repetir da barra do player, nas cores do usuário e com o contorno azul dos vizinhos; repetindo um arquivo só, leva um 1 no meio. O tema troca as cores dele como nos outros.
- [✓] (o SVG das duas setas cruzadas)
  *(0.1.114-beta; falta conferir no celular.)* O desenho, refeito no código, é o do botão de aleatório da barra do player, no azul e roxo dos vizinhos em vez dos tons do arquivo, para os temas trocarem as cores dele também.
- [✓] "Usa o Phosphor Duotone Icons"
  *(0.1.117-beta; falta conferir no celular.)* Os ícones dos botões, menus, abas e gavetas são os do Phosphor Duotone, nas cores do tema. Os desenhos do usuário ficam: a barra do player, os tipos de arquivo e os botões das gavetas. Configurações ganhou a aba Créditos, com "Icons from SVG Repo — https://www.svgrepo.com", o autor e a licença MIT.
- [✓] "cada pasta você pega um SVG que representa ela (…) DCMI você pega uma câmera, galeria você pega tipo uma montanha, aí vídeos você pega tipo um filme"
  *(0.1.117-beta; falta conferir no celular.)* O app escolhe o ícone pelo nome da pasta, em português ou inglês: câmera, montanha, filme, música, download, capturas de tela, quadrinhos, WhatsApp, Telegram e outros, 37 ao todo. Uma pasta de nome desconhecido continua com o ícone de pasta. Vale na Home e na gaveta de arquivos.
- [✓] "Falta um botão de info na barra, creditos pra todo mundo e botao sair que encerra o app"
  *(0.1.118-beta; falta conferir no celular.)* A barra da Home ganhou Info e Sair. O Info mostra a parte técnica (modelo, chip, CPU, GPU, memória, armazenamento, tela, Android e API, decodificadores de vídeo e a versão de cada biblioteca), e um toque copia uma linha ou tudo. O Sair salva as listas, fecha o servidor e encerra o app; só pergunta se houver um download ou uma conversão em andamento. Em Configurações → Créditos estão todos: o app, os ícones, os sons, os programas e cada biblioteca, com o link do GitHub e a licença, que o build tira do vcpkg sozinho. Depois vêm os donos das ferramentas, linguagens e marcas (Google, Microsoft, LLVM, Qt, Oracle, Kotlin, Python, ISO, Khronos, LunarG, Linux, GNU, MinGW-w64, X.Org, Wayland, KDE, GNOME, FFmpeg, VideoLAN, mpv, libplacebo e as ferramentas da build; o WebP é do Google) e o que o youtubedl-android leva junto no APK (o FFmpeg e o Python do Termux, o QuickJS, a mutagen, a PyCryptodome, o Apache Commons, o Jackson, o kotlinx e o XZ). No fim, o aviso de que o app foi feito com a ajuda de IA e revisado pelo autor.
- [✓] "separa o addresses.h por assunto"
  *(0.1.119-beta.)* Eram 45 arquivos recompilados, e o Kotlin inteiro, a cada endereço mudado. Agora são seis headers em `src/core/` (Android, servidores, caminhos, web, recursos, créditos), e cada arquivo inclui só o que usa. O CMake não lê mais os dois últimos, então um link novo nos créditos não reconfigura nem mexe no Kotlin.
- [✓] "ter um vcpkg dentro de cada build, que ocupa um espaço absurdo"
  *(falta conferir no celular.)* As bibliotecas ficam em `build/vcpkg_installed/<triplet>`, uma vez só para todos os builds do app e uma para os do Termux. O maestro move para lá a cópia que já existe e apaga as outras.
- [✓] "toda vez que eu vou compilar, ele compila do zero"
  *(conferido na nuvem, com o build de Android inteiro; falta o celular, com o maestro do PR 45.)* O `-c` (limpar) ficava lembrado: o menu e o "again" o repetiam em todo build. O maestro não o guarda mais. Medido com o cache ligado: o segundo build sem edição não refaz nada, e um build limpo aproveita 113 de 121 compilações (29 s em vez de 152 s).
- [✓] "Sim, faz os três consertos" (as travadas do Kotlin) e "Cria um wrapper na STL que cria uma thread bem rapidinho e já deleta"
  *(0.1.120-beta, stl 0.29.0; falta conferir no celular.)* O `owl::async::Errand`: a thread nasce para a chamada ao Android e morre com a resposta, e a tela não espera. As permissões só são lidas com a tela de Permissões aberta; o idioma, o acesso às mídias e o serviço do Image Board Helper não seguram mais a volta do app. O serviço de reprodução não segura mais uma trava enquanto fala com o Android. O log agora avisa também quando a volta do app ou a thread principal do Android trava, com a linha do Kotlin onde ela parou.
- [✓] "Faz um perf no Kotlin que a gente só fez em C++", "conserta o que estiver travando" e "Otimiza o kt"
  *(0.1.122-beta; medido no emulador, falta conferir no celular.)* O perf roda o APK num Android 16 na nuvem e diz, por thread, cada chamada ao Android, quanto levou e o que ela esperava (`docs/emulator.md`). Ele confirmou os consertos da 0.1.120: na volta do app, a thread da tela esperava o Android em 55 leituras de permissão, no idioma e no serviço, uns 180 ms por volta, e agora em nenhuma. E achou mais um: a cada volta, o serviço do Image Board Helper recomeçava e refazia a notificação na thread principal. Agora ele só renova o texto, em outra thread.
- [✓] "Tenta o r8", "Faz só pra versaao release e reldbg", "não dá para deixar a compilação do Kotlin e do Java mais agressiva também" e "troca o FFmpeg do yt-dlp pelo do player"
  *(0.1.121 a 0.1.124-beta; falta baixar um vídeo em HD no celular.)* **O R8 saiu na 0.1.134-beta** ("Entao tira o r8"): ele quebrou todo download; o resto ficou. Como era: o R8 tira do APK o Kotlin e o Java que ninguém chama, só na release e na reldebug, sem trocar os nomes das classes. Da biblioteca do yt-dlp ficam só as funções que o app usa, e com isso saem o Jackson, o AppCompat e os idiomas e recursos deles. O yt-dlp trazia um FFmpeg inteiro só para juntar vídeo e áudio, 35 MB do APK: agora ele usa o do player, por um programa pequeno. O celular também libera uns 78 MB, na primeira vez que o yt-dlp rodar.
- [✓] "Faz o -fvisibility=hidden depois que a 0.1.124 for pra main no realese"
  *(0.1.125-beta.)* A biblioteca do app mostrava uns 30 mil nomes de funções, os dela e os das bibliotecas dentro dela, e o linker guardava todas, para o caso de alguém pedir. Agora a release mostra uma só, o `main`, que o Qt procura para abrir o app, e o que ninguém chama sai. O custo: se a release cair, o log do Android traz endereços em vez de nomes; a `.debug` e a `.reldebug` continuam com todos.
- [✓] Introduzir modo PIP
  *(0.1.136-beta, 2026-12-24, "Faz o pip do owlview"; falta conferir no celular.)* Sair do app com um vídeo tocando leva o vídeo para uma janelinha por cima dos outros apps, a do próprio Android (picture-in-picture). O app diz ao Android, enquanto o vídeo toca, a forma dele e onde ele está na tela, e o Android faz o resto ao sair. Os botões da janelinha são os da notificação do player (anterior, tocar/pausar, próximo), porque o app já tinha essa sessão de mídia. Há um botão no alto do player e uma chave em Configurações → Reprodução. O X da janelinha pausa; um toque nela volta ao app. O mini player **dentro** do app continua no `TODO.md`.

## Revisão do To-Do de 2026-12-24

- [✓] um botão de desligar na barra lateral, que fecha o app e desliga o servidor
  *(0.1.118-beta; falta conferir no celular.)* O "Sair", no fim do trilho da Home. Ele encerra o app inteiro, o servidor junto; se um download ou uma conversão estiver andando, pergunta antes. O "Fechar" da notificação do servidor faz o mesmo.
- [✓] bloco para selecionar os arquivos e fazer operações em pilha
  *(0.1.142-beta, 2026-12-24, "cria um quadradinho no canto esquerdo para operações de arquivos em escala"; falta conferir no celular.)* Cada miniatura da Home e da gaveta de arquivos tem um quadradinho no canto esquerdo. Com algum marcado, um toque marca em vez de abrir, e uma barra embaixo age em todos: playlist, copiar, recortar, lixeira, ocultar e excluir. O trabalho com os arquivos roda numa thread à parte, então a tela não trava, e a pergunta é uma só.
- [✓] tela de log na versão de debug do app, com barra de comandos
  *(Está em todas as versões, em Configurações → Log → Abrir o log.)* A janela mostra as últimas linhas, com filtro por nível, e a caixa de baixo aceita comandos (`help` lista todos). Ela também exporta tudo para a pasta Download.
- [✓] scrollbar opcional
  *(0.1.146-beta, 2026-12-24; falta conferir no celular.)* Uma chave em Configurações → Aparência, desligada no começo. Ligada, as listas da Home e das gavetas mostram uma barra à direita que se arrasta para ir longe de uma vez. É a `ScrollBar` do Qt, que aqui só recebe a regra de quando aparecer (`ListScrollBar.qml`).

- [✓] botão de limpar a memória no app
  *(0.1.149-beta, 2026-12-24; falta conferir no celular.)* Configurações → Arquivos → "Liberar memória": o que o `MemoryCare` já fazia ao fechar uma gaveta, na hora, dizendo quanto o app ocupa depois (`FreeMemory.qml`, `MemoryCare::freeNow()`).

- [✓] botão de reiniciar as permissões, e também outro para redefinir o app
  *(0.1.149-beta, 2026-12-24; falta conferir no celular.)* Configurações → Permissões: os dois perguntam antes. As permissões que o Android pergunta no app voltam ao começo (`revokeSelfPermissionsOnKill`) e o app fecha; as de tela própria só saem nas configurações do Android. Redefinir o app apaga tudo o que ele guarda (`clearApplicationUserData`), nunca os arquivos.

- [✓] Abrir as permissões na interface do android
  *(0.1.149-beta, 2026-12-24; falta conferir no celular.)* O botão "Abrir nas configurações do Android", na mesma página.

- [✓] gesto para a esquerda fecha a playlist, e para a direita fecha os arquivos, se estiverem abertos
  *(0.1.149-beta, 2026-12-24; falta conferir no celular.)* O dedo empurra a gaveta para fora do lado dela, na velocidade dele, e um deslize rápido para o outro lado também a fecha (`MediaDrawer.qml`).

- [✓] resolução do vídeo na thumb, no canto superior esquerdo
  *(0.1.149-beta, 2026-12-24; falta conferir no celular.)* No canto inferior direito, ao lado da duração, como ele pediu no mesmo dia: "a resolução na miniatura você coloca no canto inferior direito" (`ResolutionBadge.qml`).

- [✓] diminuir o tamanho do texto que diz o formato: um texto pequeno no canto inferior direito, com a fonte do app e uma sombra
  *(0.1.149-beta, 2026-12-24; falta conferir no celular.)* O texto virou um desenho pequeno, de vídeo, imagem ou GIF, ao lado do quadradinho: "Coloca só um SVG de vídeo, ou representando uma imagem, ou o SVG de GIF só" (`KindBadge.qml`, `FileIcons::kindOf()`).

- [✓] em modo vertical, exibir apenas uma thumb no modo coluna, mas ela não está aparecendo inteira; e adicionar o modo de duas colunas apenas se estiver em modo vertical
  *(0.1.33-beta, 2026-12-15; achado já feito na revisão de 2026-12-24.)* O Mosaico com 1 coluna mostra a imagem inteira, de ponta a ponta, e com 2 colunas em pé; deitado, 2 a 4 colunas viram Auto.

- [✓] thumbs de ponta a ponta na tela, e exibir uma thumb vertical inteira
  *(2026-12-16; achado já feito na revisão de 2026-12-24.)* O mosaico vai de uma borda à outra da tela, e cada imagem mantém a sua forma.

- [✓] botões do meio da tela: apenas um SVG transparente bem pequeno, com sombra (https://www.svgrepo.com/download/441499/play.svg)
  *(0.1.151-beta, 2026-12-24; falta conferir no celular.)* O play e o pause que aparecem ao tocar no vídeo ficam no meio da tela, só o desenho, com sombra e sem a pílula escura atrás (`ShadowedIcon.qml`, o mesmo do tipo na miniatura). O texto dos gestos ("+10s", o brilho) continua na pílula, no alto.

- [✓] botão de desligar o servidor e mostrar o token na notificação
  *(0.1.151-beta, 2026-12-24; falta conferir no celular.)* A notificação do servidor do Image Board Helper ganhou "Desligar o servidor", a mesma chave das configurações e do bloco dos atalhos rápidos. O token virou o endereço do app em 2026-12-23, e ela o mostra até o script se conectar.

- [✓] O player na thumb é registrado apenas no vídeo e não na thumbnail em si o video da thumbnail também eu volta para o começo e rever o código do IbH porque continua extremamente superior ao código do app Eu quero um comportamento mais parecido com o que o IDH faz.
  *(0.1.152-beta, 2026-12-24; falta conferir no celular.)* Segurar a miniatura, soltar e segurar de novo continua de onde parou, por um minuto, como o `holdResume` do script (antes, só depois de deslizar o dedo). Um botão com a hora, no canto de baixo da miniatura, volta ao começo. Desde a 0.1.158-beta a capa mostra o quadro em que se soltou, por esse minuto (`LiftedFrames`).

- [✓] botão para baixo e para o topo (https://www.svgrepo.com/download/439594/chevron-bar-down-square-fill.svg): um SVG como o PgDn do teclado, no canto inferior direito, e ao lado um botão de seta para cima
  *(0.1.153-beta, 2026-12-24; falta conferir no celular.)* Na Home e nas gavetas, enquanto a lista rola e por um instante depois, dois botões de vidro lado a lado no canto inferior direito: para o fim e para o topo (`ScrollEnds.qml`). O do fim traz as páginas que faltam da galeria. O Mosaico de uma coluna continua com os quatro dele (`FeedNav.qml`).

- [✓] Controles e barra de progresso na noti
  *(Achado já feito na revisão de 2026-12-24.)* A notificação de reprodução tem anterior, tocar/pausar e próximo e a barra que se arrasta (`PlaybackService.kt`, a `MediaSession`); downloads e conversões mostram o progresso na deles.

- [✓] O download de um post de booru (o plano das tags dos boorus, 2026-11-25)
  *(Achado já feito na revisão de 2026-12-24.)* O `DownloadManager::downloadPost()` baixa o post com as tags dele, e os 7 testes que esperavam o código rodam no `tst_downloadmanager`.

- [✓] Adicionar controles no player da thumbnail
  *(0.1.157-beta, 2026-12-24; falta conferir no celular.)* Depois de segurar e soltar uma miniatura, ficam nela por um minuto dois botões no canto de baixo, à esquerda, como no script: o alto-falante, que liga ou desliga o som das prévias (a mesma chave das Configurações), e a hora, que volta ao começo. Na lista, a figura pequena só tem o da hora. O código é o `FrameChip` do `SceneThumbnail.qml`.

- [✓] Uma casca do app, só a interface sem função, em C++, WebAssembly e TypeScript, para ver a interface sem compilar o app inteiro
  *(2026-12-24; falta abrir no Firefox do celular.)* A pasta `web/`: o QML do app roda no navegador pelo Qt para WebAssembly (o `emcc`), com arquivos e playlists inventados em TypeScript. As classes do app que fazem o trabalho são dublês feitos sozinhos dos cabeçalhos. A nuvem compila (o workflow Web), e no celular um `.qml` mudado aparece ao recarregar a página. Como usar: `web/README.md`.

- [✓] O primeiro título da Home ("Continuar assistindo") escondido atrás da linha do topo
  *(0.1.164-beta, 2026-12-24; falta conferir no celular.)* Desde a 0.1.146 a barra de rolagem, mesmo desligada, mexia na posição da lista enquanto ela era criada, e a Home abria 56 px abaixo do topo. O mesmo título também ficava coberto quando a linha do topo voltava: ao abrir um menu, ao tocar na aba para subir e numa puxada curta. Agora toda lista com algo flutuando em cima usa a mesma peça, o `TopRest.qml`, e o `ScrollTop` vai ao topo de agora, não ao de quando começou. Testes: `tst_ui_scrolltop` e `tst_ui_feednav`.

- [✓] Uma demo em OpenGL ES dentro do app: um cubo de vidro ou de pedra que gira com o toque, aproxima com a pinça, com confete caindo nele, luz, textura e HDRI
  *(0.1.169-beta, 2026-12-25; falta conferir no celular.)* Na Home, Info; segure a linha que diz OpenGL ES. Um dedo gira o cubo, e ele continua girando quando você solta; dois dedos aproximam, afastam e viram. O confete cai, pousa em cima, faz sombra, gira junto e escorrega quando o cubo inclina. O cubo abre em vidro ("faz com material de vidro"): a luz dobra ao passar por ele, e o confete de trás aparece deslocado; o botão ao lado do sol troca para a pedra, a Dark Rock 02. A luz, os reflexos e o fundo vêm dos dois HDRIs que você mandou: a praia de dia (Simon's Town Rocks) e o porto à noite (Golden Bay). O app abre no que combina com a hora, e o botão de sol ou lua troca. Os autores estão nos Créditos, em Imagens. Testes: `tst_cubeworld`, `tst_environment`, `tst_ui_cube`.

- [✓] O app abrir com a tela vazia de vez em quando ("Sim, leva a correção pro OwlView na 0.1.171")
  *(0.1.171-beta, 2026-12-25; falta conferir no celular.)* O problema apareceu no Owl 3D, no emulador, e o OwlView tinha a mesma fraqueza. O Android recria a tela do app quando muda algo que o manifesto não declara, como um overlay do tema do sistema. Se isso acontece logo na partida, o Qt 6.12.1 nunca chama o `main()`, e a tela fica vazia. Com o app já aberto, o Qt fecha e abre o app de novo, até no meio de um vídeo. Agora o manifesto declara todas as mudanças que o Android conhece, e a tela não é mais trocada. O teste do emulador abre o app 4 vezes provocando essa mudança.

- [✓] O lldb dentro do APK de debug ("instala lldb dentro do apk debug", "e reldeb")
  *(0.1.172-beta, 2026-12-25; falta conferir no celular.)* O `.debug` e o `.reldebug` levam o `lldb-server` do NDK, uns 4 MB; o release não leva. Com o app aberto, `tools/lldb.sh` no Termux se prende a ele pelo Shizuku, sem copiar nada: breakpoint, variáveis, a pilha de cada thread. Ao sair, o app continua. O lldb em si é o do Termux (`pkg install lldb`). Como usar: `docs/lldb.md`.

- [✓] O player aparecendo nas fotos de novo ("Conserta o bug do play aparecendo nas fotos que voltou")
  *(0.1.175-beta, 2026-12-25; falta conferir no celular.)* Voltou na 0.1.136, junto com a janelinha flutuante. Os controles do player se escondem sozinhos sobre uma foto, mas a tela principal passou a escrever `visible: !root.pip` neles, e em QML isso toma o lugar da regra de dentro, em vez de somar. Agora só o componente decide (foto, Home por cima, janelinha). De quebra, a barra do player deixou de ser redesenhada escondida atrás da Home. Para não voltar: o `tst_ui_playercontrols` abre os controles em cada caso, e o `tst_qml_visible.py` recusa essa troca em qualquer componente do app.

- [✓] Borrar as thumbs e os nomes ("Adiciona um comando blur on/off para borrar as thumbs", "borra os nomes dos arquivos também subistitui por emojis", "Faz um togle logo no menu", "só borra o video e a preview tambem", "tem como para ligar esse modo chamar o PIN ou a digital do Android?")
  *(0.1.176-beta a 0.1.179-beta, 2026-12-26; falta conferir no celular.)* Para gravar ou mostrar a tela sem mostrar o que há nela. Liga de três jeitos, que são a mesma chave: Configurações → Aparência → "Borrar imagens e nomes"; o menu de visualização das listas (segure o botão de vista); e o comando `blur on`/`blur off` na caixa do Log ou na ponte de debug (`blur` sozinho diz como está). Fica salvo: o app reaberto continua borrado.
  - **As miniaturas:** a Home em todas as vistas, as gavetas, os downloads, as conversões, as capas das playlists e o vídeo que toca ao segurar. Cada uma é desenhada numa imagem de 8 pontos de largura, e a placa de vídeo a estica até o tamanho do quadro. Com tão poucos pontos não sobra detalhe, e isso custa menos que um filtro de desfoque de verdade, que lê muitos pontos para cada pixel.
  - **A trava:** ligar é na hora. Para desligar, o Android pede a digital, o rosto ou o PIN; se a pessoa desiste ou erra, continua borrado. Vale para os três jeitos de desligar. Quem pergunta e confere é o Android: o app só ouve sim ou não. Num celular sem bloqueio de tela, desliga direto.
  - **Os nomes:** cada arquivo ganha emojis no mesmo tamanho do título, com a extensão no fim, sempre os mesmos, então dá para seguir um arquivo de uma tela para outra. Uma conta (um hash) transforma o nome num número, e o número escolhe os emojis; dos emojis não se volta ao nome. Os emojis são desenhados por contornos: os do Android são imagens de um tamanho só, então o app leva uma fonte própria de 117 KB com os 64 que usa, feita a partir dos vetores do Google (Noto Color Emoji). Só muda o que aparece: buscar, renomear e copiar usam o nome de verdade.
  - **O player:** o vídeo é desenhado como sempre ("deixa a mesma renderização do vídeo, só coloca um efeito de borrado na frente"), e um véu por cima mostra uma cópia borrada dele, das fotos, dos GIFs e das tirinhas, quadro a quadro. Os controles ficam nítidos por cima do véu. A prévia que aparece ao arrastar a barra também borra.
  - **O que continua à mostra:** os nomes de pastas e de playlists, a caixa de renomear, as mensagens de erro, o texto do Log e a notificação do Android.
  Testes: `tst_ui_thumbblur` (compara os pixels e os nomes), `tst_emojinames`, `tst_ui_appearance`, `tst_ui_viewmenu`, `tst_ui_infowindow`, `tst_ui_seekbar`.
