# Guia rápido para agentes

**Português** · [English](AGENTS-QUICKSTART.md)

Um resumo de uma página para um agente se orientar rápido. As fontes da verdade, em ordem:
`CLAUDE.md` (regras, comandos) → os aninhados `src/`, `tests/`,
`ports/CLAUDE.md` → `done.md` (histórico) → `TODO.md` (pendências, em português).
O `docs/file-index.md` lista cada arquivo rastreado, por pasta.

## O que é isto

Um media player para Android em Qt Quick (Qt 6.12, Qt Multimedia com o backend FFmpeg),
o app OwlView, `com.rocha.owlview` (desde a 0.0.1; as classes também desde a
0.0.11, `com.example.qtmediaplayer` antes), repositório `JoaoRoch4/OwlView`
(`qtmobilemedia` até 2026-11-29). minSdk 36,
NDK r30, LLVM 23 em todo lugar (celular e nuvem, desde 2026-12-05), só OpenGL ES
(nunca Vulkan). Depende da stl `owl` (`JoaoRoch4/owl-stl`, compilada do
código em `.a` pelo `cmake/owl.cmake`). Tema Material escuro (`#121212`, sem preto
puro, destaque `#9E9E9E`). Os textos da UI em inglês, traduzidos para pt_BR em
`i18n/qtmediaplayer_pt_BR.ts`.

## Como funciona (uma tela)

```
Main.qml → UiMain.qml (o centro: o único MediaPlayer + VideoOutput, barra, gavetas, home)
  ├─ PlaylistLibrary → PlaylistModel      várias playlists / uma playlist
  ├─ HistoryList, OnlineList, SnapshotQueue   outras listas (MediaList / PlayQueue)
  ├─ MediaLists                           liga as listas entre si
  ├─ PlayerSession ← PlayQueue            toca uma fila; retomada pelo PositionBook,
  │                                       links pelo LinkResolver (yt-dlp), orientação
  ├─ StateFile                            todo o estado salvo (MessagePack <name>.bin),
  │                                       gravado fora da thread da GUI
  ├─ ThumbService                         miniaturas WebP, image://thumb/<base64url>
  ├─ TileLayout / HomeFeed / HomeStream / MasonryLayout   layouts de lista como modelos de linhas
  ├─ MediaIndex / FileBrowser             varredura do armazenamento, listagem de pastas (threads)
  ├─ DownloadManager (yt-dlp) / ReduceManager (+ src/reduce)  downloads, conversão para 1080p
  ├─ ScriptBridge + BridgeServer (+ src/ts)  HTTP num 127.x.y.z:porta sorteado, em threads próprias, para o userscript
  └─ DebugBridge                          rotas /debug/*, só nos builds depuráveis
Kotlin (android/src/com/rocha/owlview): PlayerActivity, Playback/Download/
Reduce/BridgeService, TreePicker, HeifDecoder…; o C++ os chama pelo QJniObject ou pelo
jnicall.h (o que ele chama é @JvmStatic ou const val num companion object).
```

## Regras rígidas

- O QML é só UI e E/S; tudo o que decide fica no C++ (modelos,
  propriedades, invokables, sinais). Exceção: o protocolo de `src/ts/`.
- QML fortemente tipado: `Q_GADGET` + `QML_VALUE_TYPE`, todo `Q_PROPERTY` `FINAL`,
  nenhum `var`, toda função anotada; o qmllint precisa ficar em 0 avisos.
- Nunca grave em disco nem faça fsync na thread da GUI (use o `StateFile`).
- Nenhum endereço escrito no código (desde a 0.0.9): hosts, portas, URLs, caminhos
  absolutos, recursos, o pacote Kotlin, extras, providers e os pacotes de outros
  apps são as macros `OWL_*` do `src/core/addresses.h` e dos headers ao lado,
  um por assunto (o comentário dele os lista); o CMake os lê
  (`cmake/addresses.cmake`) e o Gradle os entrega ao Kotlin
  (`BuildConfig.OWL_*`) e ao manifesto (`${OWL_*}`).
- Todo o C++ de `src/` fica no namespace da sua pasta, `owl::<category>[::<sub>]`;
  uma referência a outra categoria começa com `owl::` (`src/CLAUDE.md`).
- O log é o `owl::core::applog` (`src/core/applog/`), nunca `qDebug` e afins nem
  `Q_LOGGING_CATEGORY` (desde 2026-12-14; o `cmake/nologmacros.cmake` para o
  configure).
- Um mutex compartilhado entre threads é um `owl::core::Mutex` com
  `OWL_GUARDED_BY` (`-Werror=thread-safety`; `docs/thread-safety.md`).
- Nenhuma raiz própria do app (desde a 0.0.11, decisão do usuário de 2026-12-01;
  o `AppBase` e o `QtObj` da 0.0.93 saíram): uma classe com o modelo de objetos do Qt
  herda direto do `QObject` (ou de outra base do Qt), e o C++ puro não tem base.
  A árvore: `docs/class-diagram.md`.
- O `src/` é dividido em pastas por papel (`src/CLAUDE.md`); os includes continuam planos, então os nomes
  dos headers são únicos (senão o `cmake/sourcedirs.cmake` para o configure).
- C++: estilo do Google, nenhum `reinterpret_cast` (`std::bit_cast`), um `<name>.cpp`
  cujo header tem `Q_OBJECT` termina com `#include "moc_<name>.cpp"  // IWYU pragma: keep`,
  e o PCH nunca contém um header do projeto. Todo fonte fica num bloco unity, montado
  na hora do configure pelo `cmake/unity_blocks.py` (`cmake/unity.cmake`): edite
  os arquivos onde estão, e os novos entram num bloco sozinhos.
- Arquivo QML ou recurso novo: adicione-o ao `CMakeLists.txt` do módulo dele.
- Lógica C++ nova vem com um Qt Test (`add_qt_test` em `tests/CMakeLists.txt`);
  recursos de UI também ganham um teste pela tela (`tests/ui/uiharness`). Os testes rodam na
  nuvem (`gh workflow run tests.yml --ref main`).
- Nada de OpenSSL no APK (mbedTLS). Só os arquivos do próprio port vão em `ports/<port>/`.
- A chave de release (`~/.android/release.keystore`, o `joao.jks` desde 2026-12-13)
  serve só para assinar; nunca desinstale o app quando a assinatura não bater.
- O build é o maestro (`~/projects/maestro-build`, com o seu próprio `CLAUDE.md`); os agentes chamam
  `native maestro` com a linha inteira, nunca sozinho (sem stdin: o menu e as perguntas travam).
  O `buildApk.py`/`buildapk/` foram para `~/projects/archive/Legacy/` em 2026-12-05.
- Texto novo ou alterado: regenere e traduza o `i18n/qtmediaplayer_pt_BR.ts`.

## Comandos

```sh
native maestro B -B           # compila, assina, instala, abre (native maestro help lista todas as opções)
native maestro B -C -B        # build + verificações (qmllint, clangd, clang-tidy)
native sh -c 'cmake --preset android && cmake --build --preset android -j 3'
clangd --check=src/<folder>/<file>.cpp --check-locations=false  # não pode imprimir nenhum diagnóstico
# tests/: cmake --preset termux && cmake --build --preset termux && ctest --preset termux
# uma sessão na nuvem (Claude na web): tests/quick/, o comando dela no topo do seu CMakeLists.txt
```

As pastas de build ficam em `build/`: `build/build-no-op` para o preset do dia a dia
(`android`, `pc-android`), `build/build-<name>` para os outros
(`build/build-max`, `build/build-termux`…),
`build/build-tests` para os `tests/`. No PC com Fedora, use os presets `pc-*`
(a skill `pc-build`).

## Onde procurar

| Preciso de | Veja |
| --- | --- |
| Reprodução, retomada, orientação | `src/media/playback/playersession.*`, `src/library/home/positionbook.*` |
| Playlists e outras listas | `src/library/playlist/playlistlibrary.*`, `src/library/playlist/playlistmodel.*`, `src/library/medialists.*` |
| Estado salvo | `src/core/statefile.*`, `src/core/statecodec.h` |
| Miniaturas | `src/media/thumbs/thumbservice.*`, `src/media/thumbs/thumbqueue.*` |
| Tela inicial | `src/library/home/homefeed.*`, `src/library/home/homestream.*`, `qml/ui/home/Home*.qml` |
| Downloads / conversão | `src/jobs/downloadmanager.*`, `src/jobs/reducemanager.*`, `src/reduce/` |
| Servidor do userscript | `src/connection/bridge/bridgeserver.*`, `src/connection/bridge/scriptbridge.*`, `src/ts/bridge.mts`, `docs/image-board-helper.md` |
| Ponte de debug | `src/connection/bridge/debugbridge.*`, `src/ts/debug.mts` |
| O log do app | `src/core/applog/` (categorias em `categories.h`) |
| A stl (`owl::serial`, o log, informações de arquivo…) | `cmake/owl.cmake` (`JoaoRoch4/owl-stl`, com o seu próprio `CLAUDE.md`) |
| Árvore de classes (raízes, `Draw`, `DrawText`, listas…) | `docs/class-diagram.md` (também a página inicial do Doxygen, `native maestro B -d`) |
| Aparência das janelas e dos textos | `src/presentation/style/draw*.h`, `src/presentation/style/textvalues.h`, `docs/design.md` |
| Tema | `qml/config/Config.qml` |
| Ferramenta de build | o maestro, `~/projects/maestro-build` (`JoaoRoch4/maestro-build`) |
| CI | `.github/workflows/` |
| Histórico do design | `docs/superpowers/specs/`, `docs/superpowers/plans/`, `docs/handoff/` |

## Ferramentas do projeto

- Skills (`.claude/skills/`): `brainstorming` (antes de qualquer recurso novo),
  `cloud-builds` (qualquer coisa sobre as execuções do Actions), `cloud-tests` (um teste
  vermelho ou novo na nuvem), `build-optimization` (um build lento ou um cache miss),
  `pc-build` (compilar/assinar/instalar a partir do PC).
- Plugins (`.claude/settings.json`): design, frontend-design, superpowers,
  feature-dev, code-modernization, clangd-lsp, qt-development-skills.
- MCP (`.mcp.json`): `owlview-build` (`buildmcp/`: o status de um build local, o ccache, as
  execuções na nuvem, o dispatch, o push), `owlview-docs` (`docmcp/`: `doc_search`/`doc_symbol`
  antes do `grep`), `maestro` (`maestro mcp`, o nativo do Termux) e
  `maestro-standalone` (`../maestro-build/maestromcp/`), Sequential Thinking,
  Playwright, clion.
- Projeto C++ separado, fora do build do app: `codeindex/` (em andamento: um
  índice SQLite de `src/` feito com o Clang).
