# Compilando

**Português** · [English](Compilando-en.md)

Há três lugares para compilar: o **celular** (Termux nativo), um **PC Fedora** e o **GitHub Actions**. O APK de release é sempre assinado na máquina do dono, nunca na nuvem.

## No celular (Termux nativo)

O projeto mora no container Fedora (proot) dentro do Termux, mas os builds rodam no Termux nativo, pelo comando `native`: o Qt 6.12.1 do Termux é o host, o Qt 6.12.1 `android_arm64_v8a` oficial é o alvo, com o NDK r30 (com patch que troca o clang, o lld e o llvm-ar dele pelos do LLVM 23 do Termux) e o vcpkg do Termux. **O host e o alvo têm de ser a mesma versão:** o `qmlcachegen` do host gera C++ e bytecode amarrados à versão dele, e o 6.12.1 mudou os dois. O celular e a nuvem usam o 6.12.1 nos dois lados.

O build é o **maestro** ([JoaoRoch4/maestro-build](https://github.com/JoaoRoch4/maestro-build)), uma ferramenta à parte que ficou com as letras do antigo `buildApk.py` (o script e o pacote `buildapk/` saíram do repositório em 2026-12-05). Do container Fedora, ele roda no Termux nativo pelo `native`:

```sh
native maestro B           # build, assina, instala pelo adb (-r -g) e abre
native maestro B -C        # build e as verificações; um achado para antes de instalar
native maestro B -x        # otimização máxima (ThinLTO, -O3, QML compilado para C++)
native maestro B -D        # APK depurável, pacote .debug (lado a lado com o app)
native maestro B -X        # RelWithDebInfo depurável, pacote .reldebug
native maestro B -A        # as três versões, assinadas e instaladas, nenhuma aberta
native maestro B -t        # a versão Linux para o Termux:X11 (build/build-termux/)
native maestro B -c        # recomeça a pasta de build (menos a unitybuild/)
native maestro help        # todas as opções; native maestro usage: os comandos e exemplos
```

As letras se combinam (`-xC`, `-Ag`). `-B` devolve o terminal na hora e deixa o build rodando; o log fica em `logs/buildApk-<preset>-<data>.log`. Sem argumentos, o maestro abre um menu, que é para usar num terminal do Termux: pelo `native`, que não tem entrada, passe sempre a linha inteira (e `-P <porta>` para a porta do adb). Todo APK assinado também é copiado para `ready-apk/<pacote>-<versão>.apk`.

Só o build, sem o script: `native sh -c 'cmake --preset android && cmake --build --preset android -j 3'`.

**Memória e calor:** o lmkd do Android mata o Termux (e o container junto) quando a memória acaba, e o celular reduz o clock quando esquenta. Compile com `-j 3`, confira o `MemAvailable` antes e rode um job pesado por vez.

### Rodar no Termux:X11

`native maestro B -t` compila o preset `termux` (o Qt do Termux como Linux, Qt Multimedia sobre GStreamer) em `build/build-termux/`, e `./run-termux.sh` abre o app no Termux:X11 com o Openbox maximizando a janela. `./qml-preview.sh` recarrega o QML salvo no app em execução, sem build (o build de prévia, `build/build-termux-preview/`, sai do `native maestro B -p`).

## Na nuvem

```sh
native maestro B -g        # o build-apk.yml compila; o celular baixa, assina e instala
native maestro B -Ag       # as três versões da nuvem
gh workflow run build-apk.yml --ref main -f lint_only=true   # só o qmllint
gh workflow run tidy.yml   # o clang-tidy, só à mão (uns 19 min)
```

O `build-apk.yml` guarda entre execuções o ccache, as bibliotecas do vcpkg, os pacotes do Ubuntu e, num cache `builddir-*` à parte, os blocos unity com os tempos deles e o cache do ThinLTO. O vcpkg da nuvem fica no commit de `.github/vcpkg-commit`, o mesmo do vcpkg do Termux. A nuvem também compila com o clang 23 (`apt.llvm.org`), no lugar do clang 21 do NDK.

## No PC

O PC Fedora usa os presets `pc-*` (o Qt do instalador oficial em `/opt/Qt/6.12.0`, o NDK oficial r30) ou o próprio maestro, que detecta o PC. O fluxo de build, assinatura e adb pelo Tailscale é a skill `pc-build` (`.claude/skills/pc-build/`). No Android Studio, só a variante debug: `docs/android-studio.md`.

## Configuração

| Item | Valor |
| --- | --- |
| minSdk / target / compile | 36 / 37 / `android-37.2` |
| NDK | r30 (`30.0.16248370`) |
| AGP / Gradle / JDK do Gradle | 9.4.1 / 9.9.4 / 27 na nuvem, 25 no celular (alvo Java 17) |
| vcpkg | triplet `arm64-android36` (estático, `c++_shared`), host `arm64-termux`; a stl `owl` compilada do código em `.a` (`cmake/owl.cmake`) |
| Compilador | LLVM 23 em toda parte (celular, nuvem, presets `termux*`) |
| Pastas de build | `build/build-no-op` (preset `android`), `build/build-<preset>` para os outros |
| Renderização | OpenGL ES (o Vulkan deixa a área do vídeo vermelha) |

- **FFmpeg próprio:** `ports/ffmpeg/` sobrepõe o port do vcpkg; compartilhado, TLS pelo mbedTLS, e as cinco `lib*.so` dele substituem as do Qt Multimedia no APK. Nenhum OpenSSL vai no APK.
- **Builds mais rápidos:** PCH (headers do Qt, da std e do reflect-cpp; nunca um header do projeto), ccache, QML em bytecode (`MEDIAPLAYER_QML_AOT` compila os bindings para C++) e **blocos unity** em toda a build: o `cmake/unity_blocks.py` empacota os fontes em blocos por tamanho e nunca junta dois que tenham um nome local em comum. `<build>/unity-blocks.txt` lista os blocos; `-DMEDIAPLAYER_UNITY=OFF` desliga.
- **Os blocos ficam onde estão:** o `<build>/unitybuild/blocks.tsv` guarda os blocos de cada pasta de build com o tempo de compilação de cada um. Um arquivo novo abre um bloco próprio, em vez de deslocar todos os seguintes (o que fazia o ccache errar em quase todos). Depois de cada build, dois blocos rápidos que cabem juntos dentro do tempo do mais lento se unem no build seguinte. O `-c` do maestro apaga a pasta de build menos a `unitybuild/`.
- **Linker:** o lld (o do LLVM 23, pelo patch do NDK). Nos builds `-x` (ThinLTO) ele guarda um cache em `<build>/thinlto-cache` (até 2 GB, 1 GB na nuvem), que deixa o link incremental. No Android o app é um módulo (`qt_add_executable` vira `add_library(MODULE)`), então as flags de link valem pelo `CMAKE_MODULE_LINKER_FLAGS_*`.
- **Formatação:** todo build roda o clang-format antes (`MEDIAPLAYER_AUTO_FORMAT`); alvos `format` e `format-check`.

## Assinatura e instalação

- O app de release é assinado com a chave de release do dono, que não está em repositório nenhum. Sem ela o app nunca mais pode ser atualizado.
- Os APKs depuráveis (`.debug`, `.reldebug`) são outros pacotes, assinados com a chave de debug, e convivem com o app.
- Instalação pelo adb (`install -r -g`), com o `rish` (Shizuku) de reserva. **Nunca** pelo instalador do Android (Play Protect).
- Num `INSTALL_FAILED_UPDATE_INCOMPATIBLE`, não desinstale: isso apaga as playlists, as posições e as configurações.

## O script de build antigo

O `buildApk.py` e o pacote `buildapk/` foram para fora do repositório em 2026-12-05 e ninguém mais os mantém. As regras deles (assinatura, instalação, logs, `ready-apk/`) são as que o maestro segue; como o maestro funciona está no `CLAUDE.md` do repositório dele.
