# Compilando

Há três lugares para compilar: o **celular** (Termux nativo), um **PC Fedora** e o **GitHub Actions**. O APK de release é sempre assinado na máquina do dono, nunca na nuvem.

## No celular (Termux nativo)

O projeto mora no container Fedora (proot) dentro do Termux, mas os builds rodam no Termux nativo, pelo comando `native`: o Qt 6.12.0 do Termux é o host, o Qt 6.12.0 `android_arm64_v8a` oficial é o alvo, com o NDK r30 (com patch para o clang do Termux) e o vcpkg do Termux. **O host e o alvo têm de ser a mesma versão:** o `qmlcachegen` do host gera C++ e bytecode amarrados à versão dele, e o 6.12.1 mudou os dois. O celular fica no 6.12.0 até o Termux ter o 6.12.1; a nuvem usa o 6.12.1 nos dois lados.

```sh
./buildApk.py              # build, assina, instala pelo adb (-r -g) e abre
./buildApk.py -C           # build e as verificações; um achado para antes de instalar
./buildApk.py -x           # otimização máxima (ThinLTO, -O3, QML compilado para C++)
./buildApk.py -D           # APK depurável, pacote .debug (lado a lado com o app)
./buildApk.py -X           # RelWithDebInfo depurável, pacote .relDbg
./buildApk.py -A           # as três versões, assinadas e instaladas, nenhuma aberta
./buildApk.py -t           # a versão Linux para o Termux:X11 (build-termux/)
./buildApk.py -M           # libera memória antes (fecha apps em segundo plano)
./buildApk.py --usage      # todas as opções, com exemplos
```

As letras se combinam (`-xC`, `-Ag`). Uma execução roda num processo próprio e grava o log em `logs/buildApk-<preset>-<data>.log`; Ctrl+C a interrompe, `-T` acompanha a mais nova e `-K` a para.

Só o build, sem o script: `native sh -c 'cmake --preset android && cmake --build --preset android -j 3'`.

**Memória e calor:** o lmkd do Android mata o Termux (e o container junto) quando a memória acaba, e o celular reduz o clock quando esquenta. Compile com `-j 3`, confira o `MemAvailable` antes e rode um job pesado por vez.

### Rodar no Termux:X11

`./buildApk.py -t` compila o preset `termux` (o Qt do Termux como Linux, Qt Multimedia sobre GStreamer) em `build-termux/`, e `./run-termux.sh` abre o app no Termux:X11 com o Openbox maximizando a janela. `./qml-preview.sh` (com `-p`) recarrega o QML salvo no app em execução, sem build.

## Na nuvem

```sh
./buildApk.py -g           # o build-apk.yml compila; o celular baixa, assina e instala
./buildApk.py -Ag          # as três versões da nuvem
gh workflow run build-apk.yml --ref main -f lint_only=true   # só o qmllint
gh workflow run tidy.yml   # o clang-tidy, só à mão (uns 19 min)
```

O `build-apk.yml` guarda entre execuções o ccache, as bibliotecas do vcpkg, os pacotes do Ubuntu e, num cache `builddir-*` à parte, os blocos unity com os tempos deles e o cache do ThinLTO. O vcpkg da nuvem fica no commit de `.github/vcpkg-commit`, o mesmo do vcpkg do Termux.

## No PC

O PC Fedora usa os presets `pc-*` (o Qt do instalador oficial em `/opt/Qt/6.12.0`, o NDK oficial r30) ou o próprio `./buildApk.py`, que detecta o PC. O fluxo de build, assinatura e adb pelo Tailscale é a skill `pc-build` (`.claude/skills/pc-build/`). No Android Studio, só a variante debug: `docs/android-studio.md`.

## Configuração

| Item | Valor |
| --- | --- |
| minSdk / target / compile | 36 / 37 / `android-37.1` |
| NDK | r30 (`30.0.16248370`) |
| AGP / Gradle / JDK do Gradle | 9.4.1 / 9.8.1 / 25 (alvo Java 17) |
| vcpkg | triplet `arm64-android36` (estático, `c++_shared`), host `arm64-termux` |
| Renderização | OpenGL ES (o Vulkan deixa a área do vídeo vermelha) |

- **FFmpeg próprio:** `ports/ffmpeg/` sobrepõe o port do vcpkg; compartilhado, TLS pelo mbedTLS, e as cinco `lib*.so` dele substituem as do Qt Multimedia no APK. Nenhum OpenSSL vai no APK.
- **Builds mais rápidos:** PCH (headers do Qt, da std e do reflect-cpp; nunca um header do projeto), ccache, QML em bytecode (`MEDIAPLAYER_QML_AOT` compila os bindings para C++) e **blocos unity** em toda a build: o `cmake/unity_blocks.py` empacota os fontes em blocos por tamanho e nunca junta dois que tenham um nome local em comum. `<build>/unity-blocks.txt` lista os blocos; `-DMEDIAPLAYER_UNITY=OFF` desliga.
- **Os blocos ficam onde estão:** o `<build>/unitybuild/blocks.tsv` guarda os blocos de cada pasta de build com o tempo de compilação de cada um. Um arquivo novo abre um bloco próprio, em vez de deslocar todos os seguintes (o que fazia o ccache errar em quase todos). Depois de cada build, dois blocos rápidos que cabem juntos dentro do tempo do mais lento se unem no build seguinte. O `-c` do `buildApk.py` apaga a pasta de build menos a `unitybuild/`.
- **Linker:** o lld do NDK. Nos builds `-x` (ThinLTO) ele guarda um cache em `<build>/thinlto-cache` (até 2 GB, 1 GB na nuvem), que deixa o link incremental. No Android o app é um módulo (`qt_add_executable` vira `add_library(MODULE)`), então as flags de link valem pelo `CMAKE_MODULE_LINKER_FLAGS_*`.
- **Formatação:** todo build roda o clang-format antes (`MEDIAPLAYER_AUTO_FORMAT`); alvos `format` e `format-check`.

## Assinatura e instalação

- O app de release é assinado com a chave de release do dono, que não está em repositório nenhum. Sem ela o app nunca mais pode ser atualizado.
- Os APKs depuráveis (`.debug`, `.relDbg`) são outros pacotes, assinados com a chave de debug, e convivem com o app.
- Instalação pelo adb (`install -r -g`), com o `rish` (Shizuku) de reserva. **Nunca** pelo instalador do Android (Play Protect).
- Num `INSTALL_FAILED_UPDATE_INCOMPATIBLE`, não desinstale: isso apaga as playlists, as posições e as configurações.

## Depois de mudar o script de build

O `buildApk.py` roda como ELF compilado pelo Nuitka. Depois de mexer no `buildApk.py` ou no `buildapk/`, recompile: `python3 buildapk/build_elf.py`. Testes do script: `python3 -m unittest discover -s buildapk/tests -t .`.
