# CLAUDE.md

Este arquivo orienta o Claude Code (claude.ai/code) ao trabalhar com o código deste repositório.

**O histórico completo** (a narrativa de cada componente, o que foi medido ou conferido e quando, por que cada decisão foi tomada) está em `done.md` (seção "O CLAUDE.md antigo", o arquivo como estava em 2026-11-10 antes de ser enxugado, depois dos itens concluídos do TODO). Procure nele (`grep -n`) quando precisar dos detalhes de um componente, de um bug antigo ou de uma decisão; não o carregue inteiro. Narrativas longas novas vão para `docs/`, não para cá: este arquivo precisa ficar abaixo de 40 mil caracteres.

## O que é isto

Player de mídia para Android em Qt Quick (Qt 6.12, Qt Multimedia com o backend FFmpeg). Começou como o demo de media player do Qt (qtdoc v6.12.0, `examples/demos/mediaplayer`, importado sem mudanças no primeiro commit, `96d3fbe`). App `com.example.qtmediaplayer`, "Media Player"; no GitHub como `JoaoRoch4/qtmobilemedia` (privado, `origin`). BSD-3-Clause; `src/reduce/` é MIT; o FFmpeg próprio é LGPL-2.1-or-later; a LibRaw é linkada estaticamente (`LGPL-2.1-only OR CDDL-1.0`: antes de publicar, as fontes e os objetos dela vão junto, ou vale a CDDL). O ícone do launcher usa o logo do Qt (uma marca registrada: confira as diretrizes do Qt antes de publicar).

Trabalho pendente e o que falta conferir no celular: `TODO.md` (em português); o que foi concluído e saiu dele: `done.md`. Handoffs em `docs/handoff/`; notas sobre a velocidade do build em `docs/otimizacoes-2026-10-25.md`.

## Onde você está: celular ou PC

- **O celular (OPPO A5, Android 16):** o projeto mora no container Fedora no Termux como `~/QtMediaPlayer`; os builds rodam no **Termux nativo** (`native …`, Qt 6.12 do Termux, NDK r30, vcpkg). Tudo abaixo sobre o `buildApk.py` parte desse cenário.
- **O PC Fedora (`~/qtmobilemedia`):** gera o APK com os presets `pc-*` ou com o `./buildApk.py` (o modo `on_pc()` dele); o fluxo de build, assinatura e adb pelo Tailscale é a skill `pc-build` (`.claude/skills/pc-build/`). Nunca assine com `~/keys/joao.jks`.
- **Android Studio (o PC):** só a variante debug (`com.example.qtmediaplayer.debug`), nunca o pacote release; configuração e fluxo em `docs/android-studio.md`.

## Comandos

**Os scripts do projeto ficam no projeto** (regra do usuário): `buildApk.py`, `deploy.sh`, `run-termux.sh`, `qml-preview.sh` e `x11.sh` não chamam nada fora desta pasta, exceto ferramentas instaladas.

```sh
./buildApk.py              # build (Termux nativo), assina, instala com adb, abre
./buildApk.py -C           # build e depois as verificações (um achado para antes de instalar)
./buildApk.py --usage      # todas as opções e exemplos (-g nuvem, -x otimização máxima, -D depurável, -X depurável em RelWithDebInfo, -E/-W o ELF/exe, ...)
```

Só o build: `native sh -c 'cmake --preset android && cmake --build --preset android -j 3'`.

**Testes** (`tests/`, um projeto CMake próprio; um executável Qt Test por `tst_<name>.cpp`, compilado com os fontes do app de que ele precisa e um stub do `ThumbService` em `tests/stubs/`):
- O usuário quer que eles rodem **na nuvem**, não no celular (lento e esquenta): faça o push e leia a execução `Tests` (`.github/workflows/tests.yml`, em pushes que mexem em `src/`, `tests/` ou no workflow; à mão, `gh workflow run tests.yml --ref main`).
- `tests/CMakePresets.json` só tem `termux` e `ci` (nenhum preset de PC): no PC, use a nuvem.
- No celular, nativo, a partir de `tests/`: `cmake --preset termux && cmake --build --preset termux && ctest --preset termux` (em `build-tests/`); um teste só: `ctest --preset termux -R <name>`.
- Lógica C++ nova vem com o teste primeiro (como adicionar um, e uma pegadinha do moc: `tests/CLAUDE.md`).
- **Toda adição é testada no Qt Test, inclusive pela tela** (regra do usuário, 2026-11-15). Não basta testar o C++: o teste refaz o que o usuário faz. Ele carrega o QML, clica nos botões, arrasta de verdade (mover uma playlist ou um item da lista) e segura, e confere o efeito no model C++ e no que o QML mostra. Os eventos vêm do `QTest` (`mouseClick`, `mousePress`/`mouseMove`/`mouseRelease`, `keyClick`), nas posições dos itens na cena. Um recurso só está pronto com esses testes passando na nuvem. Como montar um: `tests/CLAUDE.md`.

**Testes do `buildapk/`:** `python3 -m unittest discover -s buildapk/tests -t .` (nunca um `tests` sozinho: esse é o projeto CMake).

**Um arquivo C++:** `clangd --check=<file> --check-locations=false` não pode imprimir nenhum diagnóstico (precisa de um configure e um build nativos para ter o `compile_commands.json` e os fontes gerados).

**Workflows na nuvem:** `.github/workflows/build-apk.yml` (o APK sem assinatura como artifact `MediaPlayerApp-unsigned`, preset `android-ci-max`; depois `all_qmllint`, `continue-on-error`: leia o log desse passo). `gh workflow run build-apk.yml --ref <branch> -f lint_only=true` só faz o lint do QML. Desde 2026-11-15 ele guarda entre execuções o ccache e as bibliotecas do vcpkg (o vcpkg fica no commit de `.github/vcpkg-commit`, o do `~/vcpkg` do Termux: um vcpkg novo muda o hash ABI de todas e recompila tudo, uns 18 min). O clang-tidy é o `tidy.yml`, à parte para não segurar o `--cloud`, e **só à mão** desde 2026-11-16 (pedido do usuário: em todo push ele gastava uns 19 min pagos): `gh workflow run tidy.yml`, que verifica tudo, inclusive os fontes dos blocos unity (`-f tidy_fix=true` sobe as correções mecânicas como `tidy-fixes.patch`). O `--cloud` não aceita uma execução que falhou. Às vezes um push não dispara execução nenhuma: `gh workflow run build-apk.yml --ref main`.

## O buildApk.py e o pacote `buildapk/`

- Por dentro (uma classe por arquivo, pyright strict, `--exe`, front e worker, os passos e o boost, as verificações): `buildapk/CLAUDE.md`. As verificações (`-C`/`-k`) só rodam quando pedidas, nunca por padrão (escolha do usuário).
- **Depois de qualquer mudança no `buildApk.py` ou no `buildapk/`, o Claude recompila o ELF** (o usuário: "sempre que mudar recompila igual cpp"): `python3 buildapk/build_elf.py` (no celular: Nuitka em `buildapk/.venv`, uns 5 min, rodando nativo, `./buildApk-termux`; no PC: `buildapk/.venv-linux`, `./buildApk-linux`; nos dois casos ele testa o arquivo `.new` antes de pôr no lugar do antigo, e limpa antes a pasta do Nuitka). O worker só roda o ELF enquanto ele for mais novo que todos os fontes.
- **Chave de release:** a `~/.android/release.keystore` do Termux e a senha dela em `~/.android/release.pass`, em nenhum repositório (o APK da nuvem vem sem assinatura; ele é assinado aqui). Sem elas o app nunca mais pode ser atualizado. Nunca recorra à chave de debug. O APK depurável (`-D`) é outro pacote (sufixo `.debug`), com a `~/.android/debug.keystore` do Termux. Num `INSTALL_FAILED_UPDATE_INCOMPATIBLE`, **nunca desinstale** por conta própria: isso perde as playlists, as posições e as configurações (sem `run-as` num build release) e as permissões concedidas.
- **Instalação:** `adb install -r -g` (o adb do Termux; o `-g` concede as permissões de runtime do manifesto, pedido do usuário de 2026-11-16); o adb conecta pelo `native --adb`, pelo `--port`, pelo mDNS através de um servidor adb do Fedora na 5038, senão pelo prompt; sem adb, pelo `rish` (`pm install`). Nunca o instalador do Android (Play Protect), nunca ligar a depuração sem fio (derruba o Shizuku). adb fora do ar é sempre avisado (uma linha, uma notificação de alerta e uma voz).
- **Logs:** `logs/buildApk-<preset>-<date>.log` (os 20 mais novos); `-v` põe o Gradle em info e grava `logs/maven-<preset>.txt`; `--cloud` guarda o log da execução em `logs/cloud-<run>.log`. Logs do app: `./buildApk.py --log`, ou `adb -s "$(native --adb)" logcat -s Qt qt.multimedia`, ou `rish -c 'logcat -s Qt qt.multimedia'`.

## Configuração do build

- **Presets** (`CMakePresets.json`): os `pc-*` tiram os caminhos de `~/.config/environment.d/qtmediaplayer.conf` (`QT_BASE=/opt/Qt/6.12.0`, o do instalador oficial), fixam o NDK oficial `30.0.16248370` e desligam o `MEDIAPLAYER_AUTO_FORMAT` (o clang-format do PC é o 22, o do Termux o 21.1.8). O `pc-android-debug` assina com a chave de debug do próprio PC, não com a do Termux. O `~/vcpkg` precisa conter a baseline do manifesto (`git merge --ff-only origin/master` se o vcpkg disser "no version database entry").
- **minSdk 36, NDK r30** (escolha do usuário: o app é para o celular dele). `ANDROID_PLATFORM android-36` nos presets; triplet do vcpkg `triplets/arm64-android36.cmake` (estático, `c++_shared`; o FFmpeg compilado como compartilhado por um override por port); triplet de host `arm64-termux`, do `~/vcpkg-triplets` do Termux. O NDK r30 recebe o patch do `~/android-sdk/termux-patch-ndk.sh` (rode de novo quando o clang do Termux mudar de versão).
- **Versões** (a última estável de cada, regra do usuário): AGP 9.4.1, Gradle 9.8.1 (`android/gradle/wrapper/`), compile SDK `android-37.1` e build-tools 37.0.0 fixados, target SDK 37, JDK 25 para o Gradle (o alvo Java do APK é 17). Subir uma delas significa o mesmo número no SDK do Termux, no `CMakeLists.txt` ou nos presets, e no `build-apk.yml`.
- **vcpkg:** o toolchain é o `~/vcpkg/scripts/buildsystems/vcpkg.cmake` do Termux, que encadeia (chainload) o do Qt. Baseline do registro builtin (sem rede). Uma biblioteca só conta depois que o `CMakeLists.txt` a linka.
- **FFmpeg próprio:** o `ports/ffmpeg/` sobrepõe o do vcpkg (overlay), compartilhado, TLS pelo mbedTLS; as cinco `lib*.so` dele substituem as do Qt Multimedia no APK. Nenhum OpenSSL no APK: o da KDAB, que só servia ao TLS do próprio Qt (que o app não usa), saiu em 2026-11-14. Detalhes e motivos: `ports/CLAUDE.md` (fora de `ports/ffmpeg/`: um arquivo editado ali dentro recompila o FFmpeg).
- **Builds mais rápidos:** PCH no `MediaPlayerApp` (headers do Qt, da std e `rfl/json.hpp` usados por 2+ fontes; **nunca um header do projeto**) e outro nos módulos QML (os headers que todo `.cpp` do qmlcache inclui); QML compilado só para bytecode, a menos que `MEDIAPLAYER_QML_AOT`; ccache (`CCACHE_BASEDIR`, `CCACHE_SLOPPINESS` nos presets, `-fno-pch-timestamp`); `-gline-tables-only`.
- **Blocos unity** (`cmake/unity.cmake`, pedido do usuário, 2026-11-16): os fontes estáveis, C++ e QML, compilam em blocos (`UNITY_BUILD_MODE GROUP`), um arquivo por bloco. **Antes de editar um fonte que está num bloco, tire-o do bloco**: editar um membro recompila o bloco inteiro, e um membro some do `compile_commands.json`, então as verificações do `-C` o pulam (escolha do usuário: arquivo estável não precisa de clang-tidy), e o clangd lê as flags dele em `<build>/clangd/` (o `.clangd`, `cmake/clangd_database.py`). O `tidy.yml`, à mão, desliga os blocos e verifica tudo. Devolva-o ao bloco quando ele assentar. Um membro novo pode colidir com outro (helpers em namespace anônimo com o mesmo nome): mude-o de bloco. `-DMEDIAPLAYER_UNITY=OFF` compila tudo sozinho de novo. **Todo `src/<name>.cpp` cujo header tem `Q_OBJECT` termina com `#include "moc_<name>.cpp"  // IWYU pragma: keep`** (um novo também).
- `QT_ANDROID_LEGACY_PACKAGING TRUE`: o youtubedl-android roda o `libpython.so` como processo a partir da pasta de bibliotecas nativas.

## Arquitetura

**Regra (do usuário): QML é só para UI e I/O.** Tudo que decide alguma coisa (o que toca em seguida, salvar e restaurar, posições, orientação, miniaturas, ordenação, layout) fica em C++, exposto ao QML como models, propriedades, invokables e sinais. O QML mostra as coisas, faz os bindings e repassa os toques.

**Módulos QML:** `MediaPlayer/` (janela, drawers, tela inicial, menus, diálogos), `MediaControls/` (a barra de reprodução), `Config/` (tema, cores, tamanhos). Para adicionar um arquivo QML ou um ícone: liste-o no `CMakeLists.txt` do módulo dele (`QML_FILES`/`RESOURCES`); os arquivos `qmldir` da árvore de fontes estão desatualizados e não são usados. Os tipos QML em C++ ficam no módulo do executável, `io.qt.filenameprovider` (o nome do demo, mantido).

**O núcleo** (`main.cpp`, `Main.qml` como hub, playlists, `PlayerSession`, `StateFile`, `ThumbService`, os layouts das listas, downloads, conversões, o lado Java): `src/CLAUDE.md`. Toda lista salva passa pelo `StateFile`; **nunca grave em disco nem faça `fsync` na thread da GUI**: isso causou os ANRs de 2026-10-18.

**QML é fortemente tipado** (regra do usuário): o que o C++ entrega ao QML é tipado, nunca um map (value types com `Q_GADGET` + `QML_VALUE_TYPE`, membros `FINAL`, um `operator==` defaulted); todo `Q_PROPERTY` é `FINAL`; parâmetros enum de invokables nomeados com a classe; enums de QML começam com maiúscula. No QML: nenhuma propriedade `var`, toda função anotada, nenhum parâmetro default, nenhum `for…of`, nenhuma arrow function local chamada depois. A categoria compiler do qmllint precisa ficar limpa (uma linha é exceção: `// qmllint disable compiler` no `mapToItem` da bolha de seek).

**Convenções de UI:** estilo Material, escuro (`#121212`; **nenhum preto puro em lugar nenhum**, regra do usuário), o cinza de destaque `#9E9E9E`. Ícones em pares `X.svg`/`X_Dark.svg` (`Config.iconName()`). Os designs vêm dos handoffs do Claude Design do usuário (seções do README citadas nos commits).

## Image Board Helper (o userscript)

O userscript do usuário para boorus no estilo Gelbooru (`JoaoRoch4/ImageBoardHelper`, `~/projects/ImageBoardHelper`; Firefox para Android + Violentmonkey) manda vídeos para este app desde a 1.14.0 dele (2026-11-13; na `main` dele desde 2026-11-14). Três botões no menu ☰ de um post de vídeo, todos um link `intent://` que o navegador entrega ao Android:

- **O contrato:** `ACTION_VIEW` no link http(s) do vídeo, `type=video/*`, `package=com.example.qtmediaplayer`, extra `S.com.example.qtmediaplayer.extra.MODE` = `play` (▶ Media Player), `download` (⬇ App) ou `reduce` (⚡ 1080p, mostrado só acima de 1920×1088). Ele cai no filtro **BROWSABLE** de links de stream do manifesto, o único tipo que o Firefox abre (os aliases de compartilhamento não são BROWSABLE). `S.android.intent.extra.TITLE` e `l.position` (ms) vão junto, ainda não lidos. Uma mudança no nome ou nos valores do extra entra nos dois repositórios juntos.
- **Aqui:** `PlayerActivity.EXTRA_MODE`/`viewMode()` (um valor desconhecido toca), `onNewIntent` → `fetch(link, reduce)` → `OpenWith::downloadRequested(link, reduce)`; um cold start lê o extra pelo `OpenWith::startDownload()`/`startReduce()`, e o `startUrl()` não o toca. `downloadShared(link, reduce)` do `Main.qml` → `DownloadManager::download()` ou `downloadAndReduce()` (a flag fica guardada em `downloads.json`) → `saved(file, reduce)` → `ReduceManager::reduceIfHeavy()` põe a conversão na fila para a pasta própria sem perguntar, assim que o ThumbService mede o vídeo acima do decodificador (o `offerIfHeavy()` continua perguntando nos outros downloads). O motor só lê arquivos locais, então um link sempre é baixado antes.
- **Referer:** um intent não consegue levar o site como Referer, que o host rápido de vídeo do rule34 pede, então o caminho do intent recebe o host de origem (mais lento). O servidor abaixo pega o host rápido com o site como Referer; o intent continua de reserva quando ele não responde.
- **O servidor (`ScriptBridge`, 2026-11-14):** só em `127.0.0.1:8745`, enquanto Configurações → Image Board Helper o liga (`Preferences::scriptBridge`, desligado por padrão). O contrato é o `types/qtmediaplayer.d.ts` do script (vale como lei; mudou um repositório, muda o outro junto): todo pedido leva `Authorization: Bearer <token>` (`Preferences::bridgeToken`, 32 bytes aleatórios em base64url, criado na primeira vez que liga, com Copiar e Novo token no painel; comparado em tempo constante, nunca lido da URL; 401), JSON nos dois sentidos com `ok` em toda resposta, `GET /v1/status` → `{app, version, api: 1}`, `POST /v1/download {url, referer?, title?, reduce}` → 202 `{id}` (400 se não for http(s)), `GET /v1/download/<id>` → status, progresso, arquivo, erro e, com `reduce`, a conversão (`waiting` até medir, `fits`, senão o status da conversão). Outros métodos dão 405 (antes do token: um preflight não tem token), rotas desconhecidas 404, corpos acima de 64 KB 413, **nunca cabeçalhos CORS** (uma página pode mandar POST ao localhost mas não lê a resposta; o token é a guarda). Um pedido por conexão, no máximo 5 s cada.
  - Parsing e roteamento puros em `src/bridgeprotocol.{h,cpp}` (formatos do reflect-cpp em `bridge::wire`, uma interface `bridge::Backend`), testados em `tests/tst_scriptbridge.cpp`; `src/scriptbridge.cpp` é o `QTcpServer` e o backend sobre `DownloadManager::queue()`/`state()` (o referer vai ao yt-dlp como `--referer` e ao `downloads.json`; um título dado fica na lista no lugar do nome de arquivo do yt-dlp) e `ReduceManager::conversionOf()`. Os ids são os da lista, válidos enquanto o app roda.
  - **`BridgeService.java`**, um foreground service do tipo `specialUse` (`FOREGROUND_SERVICE_SPECIAL_USE`, a `PROPERTY_SPECIAL_USE_FGS_SUBTYPE` do manifest), notificação contínua de baixa importância, sem wake lock: sem ele o Android congela o app em segundo plano e a porta não responde enquanto o usuário está no Firefox. Só é iniciado com o app na tela (no começo e quando a opção liga; o Android recusa em segundo plano), parado quando ela desliga. Um download que o servidor enfileira com o app em segundo plano inicia o `DownloadService`/`ReduceService` em segundo plano, o que o Android recusa a menos que o app esteja fora da otimização de bateria; o trabalho roda mesmo assim (este service mantém o processo), sem o wake lock deles.
  - **Testar sem a tela do celular:** o build do Termux, rodado nativo com `QT_QPA_PLATFORM=offscreen --scratch` e um `XDG_CONFIG_HOME` próprio cujo `MediaPlayer Scratch.conf` (QtProject) tem `prefs/scriptBridge=true` e um `prefs/bridgeToken` conhecido; então, do container, `curl -s -H 'Authorization: Bearer <token>' http://127.0.0.1:8745/v1/status`.
- Ainda não conferido no celular (a depuração sem fio estava desligada; o build na nuvem deu `startup_failure`): o caminho do intent, o servidor pelo Firefox e o service.

## Regras de código

- **Formato do C++:** estilo Google (`.clang-format`); todo build formata antes (`MEDIAPLAYER_AUTO_FORMAT`): `native cmake --build build --target format`, ou `format-check`. Uma reformatação é um commit à parte. Vale a regra de C/C++ do `~/CLAUDE.md`.
- **Casts que uma API C impõe** (handles `jlong` do JNI, `uint8_t**` do FFmpeg, buffers de bytes): `std::bit_cast<T>(p)`, com um comentário nomeando a API quando não for óbvio; **nenhum `reinterpret_cast` em lugar nenhum**, nunca `static_cast<T*>(static_cast<void*>(p))`; os dois lados do mesmo tamanho (`&onLine`, `&frame->data[0]`). Onde a API recebe bytes, `std::span<const std::byte>`/`std::as_bytes`.
- **clang-tidy:** `.clang-tidy` na raiz; `native cmake --build build --target tidy`. O plano: corrigir os achados, depois `WarningsAsErrors` e `MEDIAPLAYER_TIDY_ON_BUILD`.
- AST: `native cmake --build build --target ast`, depois `clang-check -ast-dump -ast-dump-filter=<Name> build/ast/src/<file>.ast --`.
- **qmlls:** lê o `.qmlls.ini` ignorado pelo git (`buildDir`: `build`, `build/Config`, `build/MediaControls`); ir para a definição em outro módulo cai na cópia do build: edite o fonte.

## Problemas conhecidos e o que não fazer

- **Vulkan: não.** Os quadros do MediaCodec só chegam ao scene graph como textura GL `ExternalOES`; no Vulkan a área do vídeo fica vermelha. Fica o OpenGL ES com MediaCodec.
- **A ponte de acessibilidade do Qt está desligada** (`QT_ANDROID_DISABLE_ACCESSIBILITY=1` em `PlayerActivity.onCreate`): ela travava a thread principal do Android esperando a do Qt e causava os ANRs de rotação. O TalkBack não consegue ler o app.
- **Cache do ThinLTO velho:** um build `-x` já linkou relocações `AARCH64_AUTH_RELR` que o Android não consegue aplicar (o app morria ao carregar). Confira com `llvm-readelf -d <so> | grep AUTH` (não pode imprimir nada); corrija com `-xc`.
- **Fallback silencioso para software:** se o MediaCodec não estiver disponível quando um vídeo abre, o FFmpeg decodifica na CPU sem dizer nada (nenhuma linha `c2.qti…` no log; o Info mostra "Software (FFmpeg)").
- O Qt para Android não tem ICU: o modo numérico do `QCollator` é ignorado. Use `naturalCompare()` (`src/naturalorder.h`).
- `android.app.background_running` está ligado: os event loops continuam rodando em segundo plano (downloads, conversões, reprodução).
- **Conferir a UI sem o celular:** o build do Termux num Xvfb privado do tamanho do celular (`Xvfb :99 -screen 0 720x1604x24`, `QT_SCALE_FACTOR=2 -qwindowgeometry 360x802+0+0`, um `XDG_CONFIG_HOME` de teste, `--scratch`), controlado pelo `xdotool`, capturado com `import -window root`. **Nunca capture a tela do celular nem o Termux:X11 de verdade** enquanto o usuário pode estar nele. Mate os processos de teste por um arquivo de script (o `pkill -f` nativo também enxerga os processos do container, e um padrão que aparece no próprio texto do comando mata aquela shell).
- O que limita os builds no celular é o throttling térmico, não a prioridade; o ganho vem de fazer menos trabalho (PCH, ccache, QML em bytecode).

## Claude Code no repositório

- Confira uma API do Qt na busca da documentação do Qt 6.12 (`qt-development-skills`) antes de confiar na memória; o `qmlls-lsp@local` fica no escopo do usuário (só no celular).
- GitHub Actions com o Claude GitHub App: `claude.yml` (`@claude` numa issue ou PR) e `claude-code-review.yml` (uma revisão automática de todo PR; gasta uso da assinatura e minutos do Actions). A action só confia em arquivos de workflow idênticos aos da `main`.
- O GitHub Copilot CLI (`copilot`) pode servir de conselheiro: modo Plan, "Act only as an advisor. Do not edit files.", nunca aprove os comandos de modificação dele. O `.github/copilot-instructions.md` é mais antigo que este arquivo.
