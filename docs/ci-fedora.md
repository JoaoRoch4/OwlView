# A nuvem num container Fedora Rawhide

Desde 2026-12-20 o Build APK (`build-apk.yml`), o Tests (`tests.yml`, menos o job `protocol`), o X11 (`x11.yml`) e o tidy (`tidy.yml`) rodam num container `fedora:rawhide` dentro do runner `ubuntu-24.04`. Pedidos do usuário: "E faz o OwlView parar de usar o AQT, porque tanto o package quanto o DNF ele já tem o QT 6.12.1", depois "Aí você usa um container do Fedora aí na nuvem", "Instala o Wayland também para testar" e "Instala o Android Studio inteiro logo".

Antes era o Ubuntu do runner: o Qt pelo `jurplel/install-qt-action` (o aqt), o clang 23 do `apt.llvm.org` e os `.deb` num cache por imagem.

## O que vem de onde

- **Pacotes:** do dnf, por `.github/dnf-install.sh <lista> <QT_VERSION>`, com a lista em `.github/dnf/<workflow>.txt` (o tidy usa a do Build APK). O script para com um `::error::` se o `qt6-qtbase` do Rawhide não for o `QT_VERSION` do workflow: o Rawhide sobe o Qt sozinho, e o Qt do host tem de ser o mesmo do Qt para Android (o `qmlcachegen` gera código amarrado à versão dele). Quando isso acontecer, suba o `QT_VERSION` nos workflows, no preset do celular e no Termux juntos, ou fixe o Fedora numa versão.
- **Qt do host:** o do Fedora, `QT_HOST_PATH=/usr`, `QT_HOST_PATH_CMAKE_DIR=/usr/lib64/cmake` (o preset `android-ci` lê os dois). O `qt6-qtbase-devel` do Fedora traz o `androiddeployqt`; o `qt6-qtdeclarative-devel`, o `qmlcachegen`, o `qmltyperegistrar` e o `qmllint`.
- **Qt para Android:** `.github/qt-download.py <versão> /opt/Qt android` baixa do repositório online do Qt (`download.qt.io/online/qtsdkrepository/…/Updates.xml`) os módulos que o app usa, confere o SHA-1 de cada arquivo e extrai com o 7-Zip. O Build APK o guarda no cache `qt-download-android-<versão>-<hash do script>`; o tidy só o restaura. O setup das sessões do Claude na nuvem (`.github/claude-web-setup.sh`) usa o mesmo script para o Android e para o desktop (`gcc_64`), no lugar do aqt.
- **Compilador:** o clang 23 do Fedora (`CC=clang`, `CXX=clang++` no Tests e no X11; no Build APK e no tidy, sem `CC`/`CXX`, porque os ports de autotools do vcpkg, como o x264, tomavam o `CC` pelo compilador do Android e chamavam o clang do Fedora, que não tem o runtime do Android; ali o CMake acha o clang para as ferramentas do host sozinho); no NDK r30, o `.github/ndk-llvm.sh` põe o `/usr/lib64/llvm23` no lugar do clang 21 dele (o lld 21 não lê o bitcode do ThinLTO do 22 em diante). O Fedora 44 tem o Qt 6.11 e o clang 22: por isso o Rawhide.
- **SDK do Android:** o do runner, montado como volume em `/usr/local/lib/android`; o `sdkmanager` roda no Java 25 do `setup-java`.
- **Android Studio:** `.github/android-studio.sh /opt` instala o Android Studio inteiro (versão e SHA-256 fixados no script) no Build APK e no setup das sessões na nuvem. O build não o usa; ele não vai para nenhum cache (1,5 GB empurraria os do vcpkg e do ccache para fora dos 10 GB). Sem emulador: os runners e a VM das sessões não têm `/dev/kvm`.
- **Vídeos de teste:** o `ffmpeg-free` do Fedora não tem o encoder H.264 (patentes). O X11 usa o `ffmpeg` do vcpkg (o feature `ffmpeg-cli` do `vcpkg.json`, ligado só no preset `linux-ci`; o usuário: "ffmpeg do vcpkg"), com o encoder do OpenH264 compilado do código; o `.github/x11/videocodec.sh` escolhe o libx264, o libopenh264 ou, por último, o MPEG-4 do próprio FFmpeg, conferindo cada um com um quadro. O Tests ainda grava a tela com o `ffmpeg-free` (o do vcpkg não tem o `x11grab`).
- **O que o Fedora faz diferente:** o Python é o do Rawhide (3.15), com o `pip` pelo `python3-pip` (só o caminho de reserva do `cmake/gallerydl_zipapp.py` o usa: desde 2026-12-20 as dependências do gallery-dl vêm das tags delas no GitHub); o Qt do Fedora traz `/usr/share/qt6/qtlogging.ini` com `*.debug=false`, e por isso um teste que depende do `qDebug` liga a categoria dele (`QLoggingCategory::setFilterRules`, como o `tst_owlqtlog`).
- **Wayland:** o Tests e o X11 instalam o `qt6-qtwayland` e o `sway` (o X11 também o `grim`), para rodar o app e os testes de tela num compositor Wayland além do Xvfb.

## Diferenças de um container

- O `${{ github.workspace }}` e o `${{ runner.temp }}` dos workflows são os caminhos do host. Os caches usam caminhos relativos ao workspace (`.ccache`, `vcpkg-archives`) e variáveis gravadas no `$GITHUB_ENV` a partir do `$GITHUB_WORKSPACE` do container.
- O primeiro passo instala o `git`, o `tar` e o `zstd` (o `actions/checkout` e o `actions/cache` precisam deles) e marca todo diretório como seguro para o git.
- O vcpkg fica em `/opt/vcpkg`.
- Sem `sudo`: o container já é root. O Build APK libera disco apagando, pelos volumes em `/host/*`, as pastas do runner que o build não usa.
- As chaves dos caches levam `fedora` (`vcpkg-arm64-android36-fedora-ndk…`, `ccache-<preset>-fedora-ndk…`, `vcpkg-tests-fedora-clang23-…`, `vcpkg-x11-fedora-clang23-…`): o compilador e a libstdc++ mudaram, então a primeira execução de cada um recompila as bibliotecas do vcpkg, e os caches do Ubuntu ficam até o GitHub apagá-los (7 dias sem uso).
- **O `~/.gradle`:** o runner põe o `HOME` em `/github/home`, mas o Java tira a pasta do usuário do `/etc/passwd` (`/root`). O `setup-java` procurava o cache do Gradle numa pasta e o Gradle gravava na outra, então nada era guardado e todo build baixava tudo, até o Maven Central responder 429 (2026-12-22). O Build APK define o `GRADLE_USER_HOME` como `$HOME/.gradle`.

## O que ficou no Ubuntu

O `codeindex.yml` e o job `protocol` do Tests (só TypeScript): eles continuam com `.github/apt/` e `.github/llvm-apt.sh`.
