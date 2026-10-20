# Fase A: ambiente de trabalho no PC — Plano de implementação

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Objetivo:** deixar o QtMediaPlayer pronto para ser feito no PC novo: presets e CI que já valem hoje, e, quando o PC chegar, scripts, Qt Creator com MCP, Android Studio nos arquivos reais, celular por Wi-Fi e SSH, Samba e o Claude Code configurado.

**Arquitetura:** o CMake continua sendo a fonte da verdade. Os presets versionados alimentam o Qt Creator, o VS Code e o `buildPc.py`. O Android Studio abre o `android-build` gerado, com o Gradle apontado para os arquivos reais de `android/`. O celular dispara builds no PC por SSH, e a nuvem vira CI a cada push.

**Stack:** CMake presets (versão 6), Qt 6.12.0, NDK r29, AGP 9.4.1 e Gradle 9.8.1, Kotlin, Python 3 só com a biblioteca padrão (`unittest`), GitHub Actions, OpenSSH, Samba 4.24, Fedora com KDE Plasma.

**Spec:** `docs/superpowers/specs/2026-10-19-pc-workflow-design.md` (aprovada em 2026-10-20), com o questionário respondido em `docs/superpowers/specs/2026-10-19-pc-workflow-questionario.md`.

**Duas partes:** as tarefas 1 a 3 não dependem do PC e rodam já (verificadas na nuvem, pela regra de testes do celular). As tarefas 4 a 12 rodam no PC, na ordem.

## Restrições globais

- Versões iguais no celular, na nuvem e no PC: Qt `6.12.0`, NDK `29.0.14206865`, build-tools `37.0.0`, plataforma `android-37.1`, JDK `25`, AGP `9.4.1`, Gradle `9.8.1`, BOM do Kotlin `2.4.21`, OpenSSL da KDAB no commit `b71f1470962019bd89534a2919f5925f93bc5779`, clang-format `21.1.8` (o do Termux).
- **Compilador: clang em tudo** (pedido do usuário, 2026-10-20). No Android é o do NDK; no Linux desktop, o clang do sistema com a **libstdc++** (não a libc++): os binários do Qt `gcc_64` foram compilados contra a libstdc++, e misturar as duas quebra a ABI. O `gcc_64` é só o nome da pasta do Qt.
- Os scripts do projeto ficam no projeto (`setupPc.py` e `buildPc.py` na raiz) e usam só a biblioteca padrão do Python. Os testes ficam em `tests/` e rodam com `python3 -m unittest discover -s tests -v`.
- Nunca ligar ou desligar a depuração sem fio (derruba o Shizuku), nunca `adb kill-server` no servidor da porta 5037, nunca o instalador do Android, nunca desinstalar o app (apaga a playlist, as posições e os ajustes).
- A `debug.keystore` nunca vai para o GitHub nem para o `claude-storage`.
- Tudo no `main`; commits com caminhos explícitos (`git commit -- <arquivos>`); `git pull --rebase` ao trocar de aparelho.
- C++, se tocado: estilo Google (`clang-format -i`) e `clangd --check=<arquivo> --check-locations=false` sem diagnóstico.
- O `CLAUDE.md` do projeto é em inglês; os documentos em `docs/` são em português.
- Trabalhando do celular, os testes de build vão para a nuvem (até a tarefa 9 existir; depois, para o PC por SSH).

## Foco de revisão

1. **Instalar um APK assinado com outra chave por cima do app do celular.** O Android responde `INSTALL_FAILED_UPDATE_INCOMPATIBLE`. O esperado: o `buildPc.py` para com uma mensagem que aponta a `debug.keystore`, e nunca desinstala. Teste na tarefa 6.
2. **Celular fora de alcance.** O esperado: o `buildPc.py --phone` sai com código 1 e uma mensagem em segundos, sem perguntar nada quando não há terminal, e sem mexer na depuração sem fio. Teste na tarefa 6.
3. **APK da ABI errada para o aparelho** (o x86_64 do emulador mandado ao celular). O esperado: o preset vem do alvo, e a ABI do aparelho é conferida antes de instalar. Teste na tarefa 6.
4. **Diretório de build em uso pelo Qt Creator.** O esperado: o `buildPc.py` não compila por cima, sai com código 2 e diz quem está usando. Teste na tarefa 6.
5. **O `rsync --delete` do celular apagando os builds da pasta-espelho do PC, ou escrevendo no clone onde o usuário edita.** O esperado: os diretórios de build ficam de fora e sobrevivem, e o destino é sempre `~/QtMediaPlayer-celular`. Teste na tarefa 9.

---

## Parte 1: já, sem o PC

### Tarefa 1: Presets do PC e da nuvem

**Arquivos:**
- Modificar: `CMakePresets.json`
- Modificar: `.gitignore`
- Modificar: `CLAUDE.md` (parágrafo novo "PC presets" na seção "Build, install and open")
- Criar: `tests/test_presets.py`

**Interfaces:**
- Produz (presets de configuração e de build com o mesmo nome; build com `targets: ["apk"]`, menos o `linux-ci`):
  - oculto `android-x64-host`;
  - ocultos `pc-qt-arm64` e `pc-qt-x86_64`;
  - `pc-android` → `build/`, `pc-android-debug` → `build-debug/`, `pc-emulator` → `build-emulator/`, `pc-emulator-debug` → `build-emulator-debug/`, `pc-android-max` → `build-max/`, `linux-ci` → `build-linux-ci/`.
- O `android-ci` e o `android-ci-max` mudam só de estrutura (herdam de `android-x64-host`), não de valores.

- [ ] **Passo 1: Escrever o teste que falha**

`tests/test_presets.py` carrega o `CMakePresets.json` e resolve o `inherits` (os valores do próprio preset vencem; entre os herdados, vence o primeiro da lista), com uma função auxiliar `effective(name) -> dict` que junta `cacheVariables`, `environment`, `binaryDir` e `generator`.

```python
ANDROID_CI_BEFORE = {  # android-ci de 2026-10-20, antes da tarefa 1
    "CMAKE_BUILD_TYPE": "Release",
    "CMAKE_TOOLCHAIN_FILE": "$env{VCPKG_ROOT}/scripts/buildsystems/vcpkg.cmake",
    "VCPKG_CHAINLOAD_TOOLCHAIN_FILE": "$env{QT_ROOT_DIR}/lib/cmake/Qt6/qt.toolchain.cmake",
    "VCPKG_TARGET_TRIPLET": "arm64-android",
    "VCPKG_HOST_TRIPLET": "x64-linux",
    "ANDROID_SDK_ROOT": "$env{ANDROID_HOME}",
    "ANDROID_NDK_ROOT": "$env{ANDROID_NDK_HOME}",
    "QT_HOST_PATH": "$env{QT_HOST_PATH}",
    "QT_ANDROID_ABIS": "arm64-v8a",
    "ANDROID_OPENSSL_ROOT": "$env{ANDROID_OPENSSL_ROOT}",
    "QT_HOST_PATH_CMAKE_DIR": "$env{QT_HOST_PATH}/lib/cmake",
    "QT_ANDROID_SDK_BUILD_TOOLS_REVISION": "37.0.0",
}

def test_android_ci_unchanged(self):
    eff = effective("android-ci")
    # CMAKE_EXPORT_COMPILE_COMMANDS pode vir do oculto; o resto é igual
    self.assertEqual({k: v for k, v in eff["cacheVariables"].items()
                      if k != "CMAKE_EXPORT_COMPILE_COMMANDS"}, ANDROID_CI_BEFORE)
    self.assertEqual(eff["binaryDir"], "${sourceDir}/build-ci")
    self.assertEqual(eff["environment"]["VCPKG_FORCE_SYSTEM_BINARIES"], "1")

def test_pc_presets(self):
    cases = {  # preset: (binaryDir, ABI, triplet, tipo, Qt Android)
        "pc-android": ("build", "arm64-v8a", "arm64-android", "RelWithDebInfo", "android_arm64_v8a"),
        "pc-android-debug": ("build-debug", "arm64-v8a", "arm64-android", "Debug", "android_arm64_v8a"),
        "pc-emulator": ("build-emulator", "x86_64", "x64-android", "RelWithDebInfo", "android_x86_64"),
        "pc-emulator-debug": ("build-emulator-debug", "x86_64", "x64-android", "Debug", "android_x86_64"),
        "pc-android-max": ("build-max", "arm64-v8a", "arm64-android", "Release", "android_arm64_v8a"),
    }
    for name, (bdir, abi, triplet, btype, qt) in cases.items():
        cv = effective(name)["cacheVariables"]
        self.assertEqual(effective(name)["binaryDir"], "${sourceDir}/" + bdir)
        self.assertEqual(cv["QT_ANDROID_ABIS"], abi)
        self.assertEqual(cv["VCPKG_TARGET_TRIPLET"], triplet)
        self.assertEqual(cv["CMAKE_BUILD_TYPE"], btype)
        self.assertEqual(cv["VCPKG_CHAINLOAD_TOOLCHAIN_FILE"],
                         f"$env{{QT_BASE}}/{qt}/lib/cmake/Qt6/qt.toolchain.cmake")
        self.assertEqual(cv["QT_HOST_PATH"], "$env{QT_BASE}/gcc_64")
        self.assertEqual(cv["VCPKG_HOST_TRIPLET"], "x64-linux")

def test_pc_max_flags(self):
    cv = effective("pc-android-max")["cacheVariables"]
    self.assertEqual(cv["CMAKE_INTERPROCEDURAL_OPTIMIZATION"], "ON")
    self.assertEqual(cv["CMAKE_CXX_FLAGS_RELEASE"], "-O3 -DNDEBUG -mtune=cortex-a73")
    self.assertEqual(cv["MEDIAPLAYER_QML_AOT"], "ON")
    for key in ("CMAKE_EXE_LINKER_FLAGS_RELEASE", "CMAKE_SHARED_LINKER_FLAGS_RELEASE"):
        self.assertEqual(cv[key], "-Wl,-O2 -Wl,--icf=all -Wl,--thinlto-jobs=16 "
                                  "-Wl,--thinlto-cache-dir=${sourceDir}/build-max/thinlto-cache")

def test_linux_ci(self):
    eff = effective("linux-ci")
    self.assertEqual(eff["binaryDir"], "${sourceDir}/build-linux-ci")
    self.assertEqual(eff["cacheVariables"]["CMAKE_C_COMPILER"], "clang")
    self.assertEqual(eff["cacheVariables"]["CMAKE_CXX_COMPILER"], "clang++")
    self.assertEqual(eff["cacheVariables"]["VCPKG_TARGET_TRIPLET"], "x64-linux")
    self.assertEqual(eff["cacheVariables"]["CMAKE_PREFIX_PATH"], "$env{QT_ROOT_DIR}")

def test_build_presets_exist(self):
    names = {p["name"] for p in PRESETS["buildPresets"]}
    self.assertLessEqual({"pc-android", "pc-android-debug", "pc-emulator",
                          "pc-emulator-debug", "pc-android-max", "linux-ci"}, names)
```

- [ ] **Passo 2: Rodar e ver falhar**

Rodar: `python3 -m unittest tests.test_presets -v`
Esperado: os testes dos presets novos falham com `KeyError` ou `StopIteration`. `test_android_ci_unchanged` passa (ele trava o comportamento atual).

- [ ] **Passo 3: Escrever os presets**

- **`android-x64-host`** (oculto, `generator: Ninja`) leva:
  - `CMAKE_EXPORT_COMPILE_COMMANDS: ON`;
  - `CMAKE_TOOLCHAIN_FILE`, `VCPKG_HOST_TRIPLET: x64-linux`;
  - `ANDROID_SDK_ROOT`, `ANDROID_NDK_ROOT`, `ANDROID_OPENSSL_ROOT` e `QT_ANDROID_SDK_BUILD_TOOLS_REVISION`, com os valores do `android-ci`.
- **`android-ci`** herda dele e fica só com o que é da nuvem: `binaryDir`, `environment`, `CMAKE_BUILD_TYPE`, o chainload, `QT_HOST_PATH`, `QT_HOST_PATH_CMAKE_DIR`, o triplet de destino e `QT_ANDROID_ABIS`.
- **`pc-qt-arm64` e `pc-qt-x86_64`** (ocultos) levam o chainload, `QT_HOST_PATH: $env{QT_BASE}/gcc_64`, `QT_HOST_PATH_CMAKE_DIR: $env{QT_BASE}/gcc_64/lib/cmake`, o triplet e a ABI.
- **Os presets do PC** herdam `["android-x64-host", "pc-qt-…"]`. Os `-debug` herdam do respectivo sem `-debug` e trocam só o `binaryDir` e o `CMAKE_BUILD_TYPE`. O `pc-android-max` desliga o `CMAKE_EXPORT_COMPILE_COMMANDS`, como o `android-max`.
- **`linux-ci`:** Ninja, `Release`, `CMAKE_C_COMPILER: clang`, `CMAKE_CXX_COMPILER: clang++`, a toolchain do vcpkg, `x64-linux` como host e destino, `CMAKE_PREFIX_PATH: $env{QT_ROOT_DIR}`. O vcpkg compila as bibliotecas com o mesmo compilador, porque o triplet `x64-linux` usa o `CC`/`CXX` que o CMake recebe.
- **No `.gitignore`:** `build-debug/`, `build-emulator/`, `build-emulator-debug/`, `build-linux-ci/`.

- [ ] **Passo 4: Rodar e ver passar**

Rodar: `python3 -m unittest tests.test_presets -v && cmake --list-presets=all`
Esperado: os testes passam, e o `cmake` lista os presets sem erro de leitura (o CMake do container lê o arquivo; nada é configurado).

- [ ] **Passo 5: Documentar no `CLAUDE.md`**

Um parágrafo "PC presets": os nomes acima, `QT_BASE` (com o porquê: um `QT_ROOT_DIR` só aponta para uma ABI), um diretório por ABI e por tipo, e o `android-ci` herdando de `android-x64-host`.

- [ ] **Passo 6: Commit, push e conferir a nuvem**

```bash
git commit -m "Presets for the PC; android-ci inherits a shared host preset" -- CMakePresets.json .gitignore CLAUDE.md tests/test_presets.py
git push origin main
gh run watch "$(gh run list --workflow build-apk.yml --limit 1 --json databaseId -q '.[0].databaseId')" --exit-status
```
Esperado: o run do `build-apk.yml` desse commit passa. É a prova de que o `android-ci-max` não mudou.

### Tarefa 2: Workflow `checks.yml` (job `linux` e estilo)

Num workflow próprio: se ficasse no `build-apk.yml`, uma falha do job `linux` tiraria o APK do `buildApk.py --cloud`, que só aceita runs com sucesso.

**Arquivos:**
- Criar: `.github/workflows/checks.yml`
- Modificar: `CLAUDE.md` (parágrafo "Checks" depois de "Cloud build")

**Interfaces:**
- Consome: o preset `linux-ci` (tarefa 1).
- Produz: os jobs `format` e `linux`, a cada push no `main` que toque o app (os mesmos `paths` do `build-apk.yml`, mais o próprio `checks.yml`) e por `workflow_dispatch`.

- [ ] **Passo 1: Escrever o workflow**

- **`concurrency`:** grupo `checks-${{ github.ref }}`, `cancel-in-progress: true`; `permissions: contents: read`.
- **Job `format`** (`ubuntu-24.04`):
  - checkout;
  - `pip install clang-format==21.1.8`;
  - `git ls-files '*.c' '*.cc' '*.cpp' '*.cxx' '*.h' '*.hh' '*.hpp' | grep -v '^third_party/' | xargs clang-format --dry-run --Werror`.
- **Job `linux`** (`ubuntu-24.04`, `timeout-minutes: 60`):
  - checkout e `apt-get install ninja-build libgl-dev libegl-dev libxkbcommon-dev libvulkan-dev libfontconfig1-dev libstdc++-14-dev`;
  - o clang estável mais recente pelo script do apt.llvm.org (`wget -qO- https://apt.llvm.org/llvm.sh | sudo bash`), com `clang` e `clang++` apontando para ele (`update-alternatives`), e `clang++ --version` no log. A `libstdc++-14-dev` dá ao clang a biblioteca padrão mais nova do Ubuntu 24.04 para o C++23;
  - `jurplel/install-qt-action@v4` com `version: '6.12.0'`, `host: linux`, `target: desktop`, `arch: linux_gcc_64`, `modules: qtmultimedia qtimageformats qtshadertools`, `aqtversion: '>=3.3'`, `cache: true`;
  - o mesmo passo "vcpkg" do `build-apk.yml`;
  - cache do vcpkg com a chave `vcpkg-x64-linux-${{ hashFiles('vcpkg.json', 'vcpkg-configuration.json') }}`, mesmos `VCPKG_BINARY_SOURCES` e `VCPKG_DISABLE_METRICS`;
  - `cmake --preset linux-ci` e `cmake --build --preset linux-ci`.

- [ ] **Passo 2: Commit, push e conferir os dois jobs**

```bash
git commit -m "Checks: a desktop Linux build and clang-format on every push" -- .github/workflows/checks.yml
git push origin main
gh run watch "$(gh run list --workflow checks.yml --limit 1 --json databaseId -q '.[0].databaseId')" --exit-status
```
Esperado: `format` e `linux` passam.
- Se o `format` falhar sem ninguém ter mexido no estilo, o `clang-format` do pip difere do Termux: alinhar a versão do pip à saída de `clang-format --version` do Termux e repetir.
- Se o `linux` falhar por falta de biblioteca do sistema, acrescentar o pacote do `apt` que o erro do CMake nomeia.

- [ ] **Passo 3: Provar que o job `linux` pega JNI sem guarda**

```bash
git switch -c ci-check-jni
printf '#include <QJniObject>\nstatic QJniObject probe;\n' >> src/haptics.cpp
git commit -qm "probe: unguarded JNI (to be deleted)" -- src/haptics.cpp && git push -q origin ci-check-jni
gh workflow run checks.yml --ref ci-check-jni
gh run watch "$(gh run list --workflow checks.yml --branch ci-check-jni --limit 1 --json databaseId -q '.[0].databaseId')" --exit-status
```
Esperado: o job `linux` **falha** na compilação do `haptics.cpp` (`QJniObject` não existe fora do Android). Depois apagar o branch: `git switch main && git branch -D ci-check-jni && git push origin --delete ci-check-jni`.

- [ ] **Passo 4: Documentar e commitar**

Um parágrafo "Checks" no `CLAUDE.md`: os dois jobs, por que ficam fora do `build-apk.yml`, a versão do `clang-format` e que o `linux` é o que garante os `#ifdef Q_OS_ANDROID`.

```bash
git commit -m "CLAUDE.md: the checks workflow" -- CLAUDE.md && git push origin main
```

### Tarefa 3: Gradle nos arquivos reais de `android/`

**Arquivos:**
- Criar: `android/qtmediaplayer.gradle`
- Modificar: `android/build.gradle` (tira as dependências e a lógica do projeto; lê o arquivo de propriedades e faz `apply from:` no fim)
- Modificar: `CMakeLists.txt` (logo depois do `set_target_properties` do `MediaPlayerApp`)
- Modificar: `.github/workflows/build-apk.yml` (passo de verificação depois do build)
- Modificar: `CLAUDE.md` (a seção do Gradle nos arquivos reais)

**Interfaces:**
- Produz `<build>/android-build/qtmediaplayer-source.properties` com uma linha: `androidDir=<caminho absoluto de android/ na fonte>`.
- Produz a propriedade `qtmediaplayerAndroidDir` no projeto Gradle: o `androidDir` do arquivo, ou `projectDir` quando o arquivo não existe.
- Produz a task Gradle `qtmediaplayerSources`, que imprime uma linha por diretório de `java.srcDirs` e de `kotlin.srcDirs`.

- [ ] **Passo 1: Escrever a verificação na nuvem (que falha)**

Novo passo no `build-apk.yml`, logo depois de "Build the APK":

```yaml
      - name: Gradle reads android/ from the source tree
        run: |
          cd build-ci/android-build
          ./gradlew -q qtmediaplayerSources | tee sources.txt
          grep -qxF "$GITHUB_WORKSPACE/android/src" sources.txt
          grep -qxF "$GITHUB_WORKSPACE/android/kotlin" sources.txt
```

- [ ] **Passo 2: Implementar**

- **No `CMakeLists.txt`,** dentro de `if(ANDROID)`: `file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/android-build/qtmediaplayer-source.properties" "androidDir=${CMAKE_CURRENT_SOURCE_DIR}/android\n")`.
- **No `android/build.gradle`,** fica o template do Qt mais o `buildscript` e os `repositories`. Saem as dependências do yt-dlp, do FFmpeg dele, do `androidx.core`, do BOM do Kotlin e o bloco `lint`. No fim:

```groovy
def qtmpProps = file('qtmediaplayer-source.properties')
ext.qtmediaplayerAndroidDir = projectDir.path
if (qtmpProps.exists()) {
    def p = new Properties()
    qtmpProps.withInputStream { p.load(it) }
    ext.qtmediaplayerAndroidDir = p.getProperty('androidDir')
}
apply from: "${qtmediaplayerAndroidDir}/qtmediaplayer.gradle"
```

- **O `android/qtmediaplayer.gradle`** recebe:
  - os blocos `dependencies` e `lint` que saíram, com os mesmos comentários;
  - `android.sourceSets.main.java.srcDirs = [qtAndroidDir + '/src', "${qtmediaplayerAndroidDir}/src", 'java']`;
  - `kotlin.srcDirs = [qtAndroidDir + '/src', "${qtmediaplayerAndroidDir}/src", "${qtmediaplayerAndroidDir}/kotlin"]`;
  - a task `qtmediaplayerSources`, que imprime `android.sourceSets.main.java.srcDirs` e `android.sourceSets.main.kotlin.srcDirs`, um caminho absoluto por linha.
- **`aidl.srcDirs`** continua apontando para a cópia (`'src'`), porque o projeto não tem AIDL.

- [ ] **Passo 3: Conferir localmente o arquivo de propriedades**

Rodar (no celular, nativo, configura só, sem compilar): `native cmake --preset android && cat build/android-build/qtmediaplayer-source.properties`
Esperado: `androidDir=/data/data/com.termux/files/usr/var/lib/proot-distro/containers/fedora/rootfs/root/QtMediaPlayer/android`.

- [ ] **Passo 4: Commit, push e conferir a nuvem**

```bash
git commit -m "Gradle builds android/ from the source tree, for Android Studio" -- android/build.gradle android/qtmediaplayer.gradle CMakeLists.txt .github/workflows/build-apk.yml
git push origin main
gh run watch "$(gh run list --workflow build-apk.yml --limit 1 --json databaseId -q '.[0].databaseId')" --exit-status
```
Esperado: o run passa. O passo novo imprime `…/qtmobilemedia/android/src` e `…/android/kotlin`, e não `android-build/src`. O APK continua com as mesmas classes (o yt-dlp e o FFmpeg dele vêm do `qtmediaplayer.gradle`).

- [ ] **Passo 5: Documentar no `CLAUDE.md` e commitar**

Na seção do Android (perto de "Versions"): a tabela de três partes da seção 3 do design (Java/Kotlin real; dependências em `qtmediaplayer.gradle`; manifest e `res/` pela cópia), o arquivo de propriedades e o recurso de cair na cópia quando o arquivo falta.

```bash
git commit -m "CLAUDE.md: Gradle and the real android/ files" -- CLAUDE.md && git push origin main
```

---

## Parte 2: no PC

**Antes da tarefa 4**, feito pelo usuário com o PC instalado:
- Fedora com KDE Plasma;
- `sudo dnf install git gh` e `gh auth login`;
- `git clone https://github.com/JoaoRoch4/qtmobilemedia ~/QtMediaPlayer`;
- o Claude Code instalado, aberto em `~/QtMediaPlayer` para executar daqui em diante.

### Tarefa 4: `setupPc.py`

**Arquivos:**
- Criar: `setupPc.py` (executável, `#!/usr/bin/env python3`)
- Criar: `tests/test_setuppc.py`

**Interfaces:**
- Produz, importáveis de `setupPc`:
  - `SYSTEM_PACKAGES: list[str]`;
  - `missing_packages(installed: set[str]) -> list[str]`;
  - `sdk_packages() -> list[str]`;
  - `qt_missing(qt_base: Path) -> list[str]`;
  - `environment_conf(home: Path) -> str`;
  - `normalize_digest(text: str) -> str`;
  - `keytool_sha256(output: str) -> str | None`;
  - `apksigner_sha256(output: str) -> str | None`.
- Produz `~/.config/environment.d/qtmediaplayer.conf`, com as variáveis `QT_BASE`, `ANDROID_HOME`, `ANDROID_NDK_HOME`, `VCPKG_ROOT` e `ANDROID_OPENSSL_ROOT`, que a tarefa 6 lê.

- [ ] **Passo 1: Escrever os testes que falham**

```python
def test_system_packages(self):
    for name in ("cmake", "ninja-build", "clang", "clang-tools-extra", "git", "gh",
                 "python3", "rsync", "java-25-openjdk-devel", "android-tools",
                 "openssh-server", "samba", "samba-client", "akmod-nvidia",
                 "vulkan-tools"):
        self.assertIn(name, setupPc.SYSTEM_PACKAGES)
    self.assertEqual(setupPc.missing_packages({"cmake", "git"}),
                     [p for p in setupPc.SYSTEM_PACKAGES if p not in {"cmake", "git"}])

def test_sdk_packages(self):
    self.assertEqual(setupPc.sdk_packages(), [
        "platform-tools", "emulator", "platforms;android-37.1", "build-tools;37.0.0",
        "ndk;29.0.14206865", "system-images;android-37;google_apis;x86_64"])

def test_qt_missing(self):
    base = Path(self.tmp)  # só o gcc_64 completo; os dois Android vazios
    for sub in ("lib/cmake/Qt6Multimedia", "lib/cmake/Qt6ShaderTools", "plugins/imageformats"):
        (base / "gcc_64" / sub).mkdir(parents=True)
    (base / "gcc_64/plugins/imageformats/libqwebp.so").touch()
    (base / "android_arm64_v8a/lib/cmake/Qt6Multimedia").mkdir(parents=True)
    self.assertEqual(setupPc.qt_missing(base), ["android_arm64_v8a", "android_x86_64"])

def test_environment_conf(self):
    conf = setupPc.environment_conf(Path("/home/u"))
    self.assertEqual(conf.splitlines(), [
        "QT_BASE=/home/u/Qt/6.12.0",
        "ANDROID_HOME=/home/u/Android/Sdk",
        "ANDROID_NDK_HOME=/home/u/Android/Sdk/ndk/29.0.14206865",
        "VCPKG_ROOT=/home/u/vcpkg",
        "ANDROID_OPENSSL_ROOT=/home/u/android_openssl"])

def test_digests(self):
    self.assertEqual(setupPc.keytool_sha256("\t SHA256: 1A:2B:3C\n"), "1a2b3c")
    self.assertEqual(setupPc.apksigner_sha256(
        "Signer #1 certificate SHA-256 digest: 1a2b3c\n"), "1a2b3c")
    self.assertIsNone(setupPc.apksigner_sha256("nothing"))
```

- [ ] **Passo 2: Rodar e ver falhar**

Rodar: `python3 -m unittest tests.test_setuppc -v`
Esperado: FAIL com `ModuleNotFoundError: No module named 'setupPc'`.

- [ ] **Passo 3: Implementar o `setupPc.py`**

`main()` executa, nesta ordem, e no fim imprime um resumo com ✓ ou ✗ por item:
1. **Pacotes do sistema** (`rpm -q` para cada um). Imprime `sudo dnf install <faltando>` e, se o `akmod-nvidia` falta, a linha que habilita o RPM Fusion. Sem acesso de escrita a `/dev/kvm`, imprime `sudo dnf group install virtualization && sudo usermod -aG kvm $USER`. **Não roda `sudo`.**
2. **Qt** (`qt_missing(~/Qt/6.12.0)`). Para o que falta, imprime que no instalador oficial é preciso marcar Qt 6.12.0 → Desktop, Android arm64-v8a e Android x86_64, e Additional Libraries → Qt Multimedia, Qt Image Formats e Qt Shader Tools. Confere também o Qt Creator em `~/Qt/Tools/QtCreator/bin/qtcreator`.
3. **SDK:** `sdkmanager --install <sdk_packages()>`, com `~/Android/Sdk/cmdline-tools/latest/bin/sdkmanager`, que o Android Studio instala.
4. **vcpkg:** `git clone https://github.com/microsoft/vcpkg ~/vcpkg && ~/vcpkg/bootstrap-vcpkg.sh -disableMetrics`, se não existe.
5. **OpenSSL da KDAB:** o mesmo checkout esparso do `build-apk.yml` em `~/android_openssl`, com `ssl_3/arm64-v8a ssl_3/x86_64 ssl_3/include`, no commit das restrições globais.
6. **`environment.d`:** escreve `environment_conf(Path.home())` em `~/.config/environment.d/qtmediaplayer.conf`, se o conteúdo mudou.
7. **Chave de assinatura:**
   - o SHA-256 de `keytool -list -v -keystore ~/.android/debug.keystore -storepass android`;
   - se há celular no adb, o do app instalado: `adb shell pm path com.example.qtmediaplayer`, `adb pull` do `base.apk` para um temporário e `apksigner verify --print-certs`;
   - os dois são comparados. Se diferem, o script **para** com a mensagem "a debug.keystore não é a do celular".

- [ ] **Passo 4: Rodar os testes e ver passar**

Rodar: `python3 -m unittest tests.test_setuppc -v`
Esperado: PASS.

- [ ] **Passo 5: Rodar no PC até o resumo ficar todo com ✓**

Rodar: `./setupPc.py`, seguir as instruções que ele imprime (o `sudo dnf`, o instalador do Qt, o Android Studio pelo JetBrains Toolbox), sair da sessão e entrar de novo (para o `environment.d`), e rodar `./setupPc.py` outra vez.
Esperado:
- tudo ✓, menos a chave de assinatura, que espera a tarefa 5;
- `systemctl --user show-environment | grep QT_BASE` mostra `QT_BASE=/home/<usuário>/Qt/6.12.0`.

- [ ] **Passo 6: Commit**

```bash
git commit -m "setupPc.py: what the PC needs, checked and installed" -- setupPc.py tests/test_setuppc.py && git push origin main
```

### Tarefa 5: Celular conectado e a chave do celular no PC

Sem código. São as verificações 1 a 3 do design.

**Arquivos:**
- Modificar: `CLAUDE.md` (seção "PC", subseção "Phone connection")

- [ ] **Passo 1: Depuração USB no OPPO**

No celular:
- tocar 7 a 10 vezes em Configurações → Sobre o dispositivo → Versão → Número da versão;
- em Sistema e atualização → Opções do desenvolvedor, ligar "Depuração USB";
- com o sistema em inglês, ligar "Disable system optimization".

No PC: `adb devices`.
Esperado: o celular aparece como `device`, sem `sudo` e sem `no permissions`. Se aparecer `no permissions`, as regras udev do `android-tools` não foram aplicadas: rodar `sudo udevadm control --reload && sudo udevadm trigger` e reconectar o cabo.

- [ ] **Passo 2: Pareamento Wi-Fi pelo Android Studio**

Device Manager → *Pair Devices Using Wi-Fi* → QR code lido pelo celular (Opções do desenvolvedor → Depuração sem fio → Parear com QR code).
Esperado: `adb devices` mostra um serial `adb-…._adb-tls-connect._tcp` como `device`, e o `adb mdns services` lista `_adb-tls-connect._tcp` com IP e porta.

- [ ] **Passo 3: Trazer a chave do celular**

No container do celular: `cp /data/data/com.termux/files/home/.android/debug.keystore /storage/emulated/0/Download/debug.keystore`
No PC:
```bash
adb pull /sdcard/Download/debug.keystore ~/.android/debug.keystore
adb shell rm /sdcard/Download/debug.keystore
chmod 600 ~/.android/debug.keystore
./setupPc.py
```
Esperado: o item da chave de assinatura fica ✓ (o mesmo SHA-256 do app instalado), e o arquivo não fica em `Download`.

- [ ] **Passo 4: Documentar e commitar**

Subseção "Phone connection" no `CLAUDE.md`: USB (os passos do ColorOS), Wi-Fi pelo Android Studio, a chave copiada (nunca pelo GitHub), um servidor adb só na porta 5037 e nada de `adb kill-server`.

```bash
git commit -m "CLAUDE.md: the phone from the PC" -- CLAUDE.md && git push origin main
```

### Tarefa 6: `buildPc.py`

**Arquivos:**
- Criar: `buildPc.py` (executável)
- Criar: `tests/test_buildpc.py`

**Interfaces:**
- Consome os presets da tarefa 1 e o `environment.d` da tarefa 4.
- Produz a linha de comando `./buildPc.py [--phone | --emulator [--avd NOME]] [--debug | --max] [--no-install] [--no-run] [--log] [--clean]`, usada pela tarefa 9.
- Produz, importáveis de `buildPc`:
  - `preset_for(target: str, debug: bool, max_: bool) -> str`;
  - `binary_dir(preset: str, presets: dict, source: Path) -> Path`;
  - `needs_configure(build: Path, presets_file: Path) -> bool`;
  - `jobs_for(available_mb: int, cpus: int) -> int`;
  - `build_dir_busy(build: Path, proc: Path = Path("/proc")) -> str | None`;
  - `find_apk(build: Path) -> Path`;
  - `needs_signing(apk: Path) -> bool`;
  - `parse_devices(out: str) -> list[tuple[str, str]]`;
  - `phone_serial(devices) -> str | None`;
  - `emulator_serial(devices) -> str | None`;
  - `parse_mdns(out: str) -> list[str]`;
  - `abi_for(preset: str) -> str`;
  - `abi_matches(preset: str, abilist: str) -> bool`;
  - `install_failure_message(out: str) -> str | None`.
- Códigos de saída: 0 ok; 1 sem aparelho ou falha de build ou instalação; 2 diretório de build em uso.

- [ ] **Passo 1: Escrever os testes que falham**

```python
def test_preset_for(self):
    self.assertEqual(buildPc.preset_for("phone", False, False), "pc-android")
    self.assertEqual(buildPc.preset_for("phone", True, False), "pc-android-debug")
    self.assertEqual(buildPc.preset_for("emulator", False, False), "pc-emulator")
    self.assertEqual(buildPc.preset_for("emulator", True, False), "pc-emulator-debug")
    self.assertEqual(buildPc.preset_for("phone", False, True), "pc-android-max")
    with self.assertRaises(ValueError):
        buildPc.preset_for("emulator", False, True)

def test_binary_dir(self):  # com o CMakePresets.json real
    self.assertEqual(buildPc.binary_dir("pc-emulator-debug", PRESETS, ROOT), ROOT / "build-emulator-debug")

def test_jobs_for(self):
    self.assertEqual(buildPc.jobs_for(20000, 32), 16)
    self.assertEqual(buildPc.jobs_for(60000, 32), 32)
    self.assertEqual(buildPc.jobs_for(1000, 32), 2)

def test_needs_configure(self):
    build, presets = Path(self.tmp) / "b", Path(self.tmp) / "CMakePresets.json"
    presets.write_text("{}"); build.mkdir()
    self.assertTrue(buildPc.needs_configure(build, presets))      # sem CMakeCache.txt
    cache = build / "CMakeCache.txt"; cache.touch()
    os.utime(presets, (1, 1))
    self.assertFalse(buildPc.needs_configure(build, presets))     # cache mais novo
    os.utime(presets, None); os.utime(cache, (1, 1))
    self.assertTrue(buildPc.needs_configure(build, presets))      # presets mais novo

def test_build_dir_busy(self):  # Foco de revisão 4
    # proc falso: <tmp>/proc/4242/comm = "ninja\n", <tmp>/proc/4242/cwd -> <build>
    self.assertEqual(buildPc.build_dir_busy(build, fake_proc), "ninja (pid 4242)")
    self.assertIsNone(buildPc.build_dir_busy(other_build, fake_proc))

def test_find_apk_and_signing(self):  # o .apk mais novo em android-build/build/outputs/apk/*/
    self.assertEqual(buildPc.find_apk(build).name, "android-build-release-unsigned.apk")
    self.assertTrue(buildPc.needs_signing(Path("android-build-release-unsigned.apk")))
    self.assertFalse(buildPc.needs_signing(Path("android-build-debug.apk")))

DEVICES = ("List of devices attached\n"
           "adb-AB12-x._adb-tls-connect._tcp\tdevice\n"
           "emulator-5554\tdevice\n"
           "R58M\toffline\n")

def test_serials(self):  # Foco de revisão 2
    devs = buildPc.parse_devices(DEVICES)
    self.assertEqual(buildPc.phone_serial(devs), "adb-AB12-x._adb-tls-connect._tcp")
    self.assertEqual(buildPc.emulator_serial(devs), "emulator-5554")
    self.assertIsNone(buildPc.phone_serial(buildPc.parse_devices("List of devices attached\n")))

def test_parse_mdns(self):
    out = "List of discovered mdns services\nadb-AB12-x\t_adb-tls-connect._tcp\t192.168.1.50:37123\n"
    self.assertEqual(buildPc.parse_mdns(out), ["192.168.1.50:37123"])

def test_abi(self):  # Foco de revisão 3
    self.assertEqual(buildPc.abi_for("pc-emulator"), "x86_64")
    self.assertEqual(buildPc.abi_for("pc-android-max"), "arm64-v8a")
    self.assertTrue(buildPc.abi_matches("pc-android", "arm64-v8a,armeabi-v7a"))
    self.assertFalse(buildPc.abi_matches("pc-emulator", "arm64-v8a,armeabi-v7a"))

def test_install_failure(self):  # Foco de revisão 1
    msg = buildPc.install_failure_message(
        "Failure [INSTALL_FAILED_UPDATE_INCOMPATIBLE: Existing package ... signatures do not match]")
    self.assertIn("debug.keystore", msg)
    self.assertIsNone(buildPc.install_failure_message("Success"))

def test_never_touches_wireless_debugging_or_uninstalls(self):  # Focos 1 e 2
    src = (ROOT / "buildPc.py").read_text()
    for forbidden in ("adb_wifi_enabled", "kill-server", "uninstall", "termux-open"):
        self.assertNotIn(forbidden, src)
```

- [ ] **Passo 2: Rodar e ver falhar**

Rodar: `python3 -m unittest tests.test_buildpc -v`
Esperado: FAIL com `ModuleNotFoundError: No module named 'buildPc'`.

- [ ] **Passo 3: Implementar o `buildPc.py`**

As funções acima, com:
- `jobs_for = max(2, min(cpus, available_mb // 1200))`, com o `MemAvailable` do `/proc/meminfo`;
- `build_dir_busy` procura em `/proc/*/` um processo `ninja`, `cmake`, `clang`, `clang++` ou `java` cujo `cwd` esteja dentro do diretório de build.

O fluxo do `main()` é um passo cronometrado por vez, como no `buildApk.py`:
1. Se o diretório está em uso, imprime quem usa e sai com 2.
2. `--clean` apaga o diretório de build.
3. Configura com `cmake --preset <preset>` só se `needs_configure`.
4. Compila com `cmake --build --preset <preset> -j <jobs_for>`.
5. Assina com `apksigner sign --ks ~/.android/debug.keystore --ks-pass pass:android` para `<build>/android-build/MediaPlayerApp-signed.apk` quando `needs_signing`.
6. Acha o aparelho:
   - `--phone`: se não há `phone_serial`, tenta `adb connect` em cada endereço do `parse_mdns(adb mdns services)`; sem nenhum, sai com 1 dizendo para parear pelo Android Studio;
   - `--emulator`: se não há `emulator_serial`, roda `emulator -avd <--avd, padrão oppo-a5> -no-snapshot-save` em segundo plano e espera `getprop sys.boot_completed` igual a 1, até 180 s.
7. Confere `abi_matches` contra `getprop ro.product.cpu.abilist`.
8. `adb -s <serial> install -r <apk>`; se `install_failure_message` não for `None`, imprime e sai com 1.
9. Abre com `am start -n com.example.qtmediaplayer/.PlayerActivity`, salvo com `--no-run`.
10. `--log` segue `logcat --pid=<pidof com.example.qtmediaplayer>`.

Sem `input()`: nada pergunta, o script nunca trava esperando o usuário.

- [ ] **Passo 4: Rodar os testes e ver passar**

Rodar: `python3 -m unittest tests.test_buildpc -v`
Esperado: PASS.

- [ ] **Passo 5: Rodar de verdade nos três alvos**

```bash
./buildPc.py --emulator --no-run    # cria o vcpkg x64-android: o primeiro demora
./buildPc.py --phone
./buildPc.py --max --no-run
```
Esperado:
- os três instalam;
- no emulador, abrir um link https (o vídeo de exemplo do Qt) toca: o OpenSSL x86_64 da KDAB carregou (verificação 7);
- no celular, o app abre com a playlist e as posições de antes;
- uma segunda chamada de `./buildPc.py --phone` sem mudanças leva menos de um minuto até o app abrir.

- [ ] **Passo 6: Commit**

```bash
git commit -m "buildPc.py: build, install and open from the PC" -- buildPc.py tests/test_buildpc.py && git push origin main
```

### Tarefa 7: Qt Creator, AVDs e MCP

**Arquivos:**
- Criar: `.mcp.json`
- Modificar: `CLAUDE.md` (subseção "Qt Creator")

**Interfaces:**
- Consome os presets da tarefa 1.
- Produz os AVDs `oppo-a5` (usado como padrão por `buildPc.py --emulator`) e `pixel`, e o servidor MCP `qtcreator`.

- [ ] **Passo 1: Configurar o Qt Creator**

- **Preferences → SDKs → Android:** JDK `/usr/lib/jvm/java-25-openjdk`, SDK `~/Android/Sdk`, NDK `29.0.14206865`.
- **Preferences → Kits:** conferir que existem os kits Android arm64-v8a e x86_64 do Qt 6.12.0 (clang do NDK), e o Desktop do Qt 6.12.0 com o compilador trocado para o **Clang** do sistema (C e C++), não o GCC.
- **Abrir o projeto e importar os presets** `pc-android`, `pc-android-debug`, `pc-emulator` e `pc-emulator-debug`.
- **Em Projects → Build → Build Android APK:** *Sign package* com `~/.android/debug.keystore`, senha `android`, alias `androiddebugkey`.

- [ ] **Passo 2: Criar os dois AVDs**

Em Preferences → Devices → Add → Android Device:
- `oppo-a5` e `pixel`, os dois com `system-images;android-37;google_apis;x86_64`;
- o `pixel` com a definição de aparelho `pixel_8`.

Depois, em `~/.android/avd/oppo-a5.avd/config.ini`: `hw.lcd.width=720`, `hw.lcd.height=1604`, `hw.lcd.density=320` (360 dp de largura, como o celular).

Esperado: `emulator -list-avds` lista os dois, e `adb -s emulator-5554 shell wm size` no `oppo-a5` diz `720x1604`.

- [ ] **Passo 3: Verificação 4, pelo Qt Creator**

Com o kit e o preset `pc-emulator` ativos e o AVD `oppo-a5` ligado: Run.
Esperado: o Qt Creator compila, instala e abre o app no AVD.
Se o kit vindo do preset não fizer o deploy, a alternativa é usar o kit Android x86_64 do Qt Creator. Ele é configurado na *Initial Configuration*, com `CMAKE_TOOLCHAIN_FILE`, `VCPKG_CHAINLOAD_TOOLCHAIN_FILE`, `VCPKG_TARGET_TRIPLET`, `VCPKG_HOST_TRIPLET` e `ANDROID_OPENSSL_ROOT` iguais aos do `pc-emulator`. O que funcionou fica anotado no `CLAUDE.md`.

- [ ] **Passo 4: MCP**

- Em Help → About Plugins (Extensions), ativar "MCP Server" e reiniciar. Em Tools → MCP Server → About MCP Server, confirmar `127.0.0.1:3001`.
- Criar o `.mcp.json` com `{"mcpServers": {"qtcreator": {"type": "sse", "url": "http://127.0.0.1:3001/sse"}}}`.
- Abrir o Claude Code na pasta do projeto, aprovar o servidor do projeto e rodar `claude mcp list`.

Esperado: `qtcreator` aparece como conectado. Pelo Claude Code:
- `list_build_configs` devolve os presets importados;
- `switch_build_config` para `pc-emulator` seguido de `build` termina com `list_issues` vazio;
- `run_project` instala e abre no AVD (verificações 5 e 6). Se a janela de escolher dispositivo abrir, escolher uma vez e marcar como padrão do kit.

- [ ] **Passo 5: Documentar e commitar**

Subseção "Qt Creator" no `CLAUDE.md`: os kits, os AVDs, a assinatura, o MCP (as ferramentas que o Claude Code usa e as que faltam: dispositivo, AVD, logcat, que ficam com o `buildPc.py`) e a regra de não compilar o mesmo diretório em paralelo.

```bash
git commit -m "Qt Creator's MCP server for Claude Code; Qt Creator setup" -- .mcp.json CLAUDE.md && git push origin main
```

### Tarefa 8: Android Studio nos arquivos reais

Verificação 9 do design, mais o ciclo só de Java/Kotlin.

**Arquivos:**
- Modificar: `CLAUDE.md` (subseção "Android Studio")

**Interfaces:**
- Consome a tarefa 3 (o `qtmediaplayer-source.properties` e o `qtmediaplayer.gradle`) e a tarefa 6 (um `build/` já compilado).

- [ ] **Passo 1: Abrir e sincronizar**

No Android Studio: Open → `~/QtMediaPlayer/build/android-build`. Em Settings → Build Tools → Gradle → Gradle JDK, escolher o 25. Sincronizar.
Esperado: a sincronização termina sem erro, e a árvore do projeto mostra `PlayerActivity.java` com o caminho `~/QtMediaPlayer/android/src/…`, e não `build/android-build/src/…`.

- [ ] **Passo 2: Editar o arquivo real e rodar só o Gradle**

- No Android Studio, mudar o texto de um `Log`/comentário do `PlayerActivity.java` e conferir `git -C ~/QtMediaPlayer diff --stat android/src`: o arquivo da fonte mudou.
- Rodar o app pelo Run do Android Studio no celular.

Esperado: instala em segundos, sem recompilar o C++, e o app atualiza no lugar (mesma chave). Desfazer a mudança.

- [ ] **Passo 3: O properties sobrevive ao `androiddeployqt`**

Rodar: `./buildPc.py --phone --no-run && cat build/android-build/qtmediaplayer-source.properties`
Esperado: o arquivo continua lá, com `androidDir=/home/<usuário>/QtMediaPlayer/android`.

- [ ] **Passo 4: Documentar e commitar**

Subseção "Android Studio" no `CLAUDE.md`: abrir o `android-build`, o Gradle JDK 25, o ciclo (só Java/Kotlin pelo Run do Android Studio; C++, QML, manifest e `res/` por build do CMake e depois sincronizar), o Logcat e o Device Manager.

```bash
git commit -m "CLAUDE.md: Android Studio on the real android/ files" -- CLAUDE.md && git push origin main
```

### Tarefa 9: O PC como servidor de build do celular

Verificação 10 do design.

**Arquivos:**
- Modificar: `buildApk.py` (opção `--on-pc` e duas funções)
- Criar: `tests/test_onpc.py`
- Modificar: `CLAUDE.md` (subseção "Building on the PC from the phone")
- Fora do repositório: `/etc/ssh/sshd_config.d/50-qtmediaplayer.conf` e o firewall no PC; `~/.ssh/config` e a chave no container do celular; `~/.claude/settings.json` (auto mode) no celular.

**Interfaces:**
- Consome a linha de comando do `buildPc.py` (tarefa 6).
- Produz, importáveis de `buildApk`:
  - `PC_MIRROR = "QtMediaPlayer-celular"`;
  - `RSYNC_EXCLUDES: list[str]`;
  - `pc_rsync_command(source: Path, host: str = "pc") -> list[str]`;
  - `pc_build_command(pc_args: list[str], host: str = "pc") -> list[str]`;
  - `pc_args_for(args: argparse.Namespace) -> list[str]`.

- [ ] **Passo 1: Escrever os testes que falham**

```python
def test_rsync_command(self):  # Foco de revisão 5
    cmd = buildApk.pc_rsync_command(Path("/root/QtMediaPlayer"))
    self.assertEqual(cmd[:3], ["rsync", "-a", "--delete"])
    self.assertNotIn("--delete-excluded", cmd)
    self.assertEqual(cmd[-2:], ["/root/QtMediaPlayer/", "pc:QtMediaPlayer-celular/"])
    for pattern in (".git/", "build*/", ".cache/", ".qtcreator/", "vcpkg_installed/",
                    "__pycache__/", ".#*", "#*#", ".buildApk-boost.json"):
        self.assertIn(f"--exclude={pattern}", cmd)

def test_build_command(self):
    self.assertEqual(buildApk.pc_build_command(["--phone", "--no-run"]),
                     ["ssh", "pc", "cd ~/QtMediaPlayer-celular && ./buildPc.py --phone --no-run"])

def test_pc_args_for(self):
    ns = argparse.Namespace(max_optimization=True, no_run=True, log=False, no_install=False, clean=False)
    self.assertEqual(buildApk.pc_args_for(ns), ["--phone", "--max", "--no-run"])
```

- [ ] **Passo 2: Rodar e ver falhar**

Rodar (no container do celular): `python3 -m unittest tests.test_onpc -v`
Esperado: FAIL com `AttributeError: module 'buildApk' has no attribute 'pc_rsync_command'`. Se importar o `buildApk` disparar o `main()`, guardar a chamada com `if __name__ == "__main__":` no mesmo passo 3.

- [ ] **Passo 3: Implementar o `--on-pc`**

- As três funções, mais a opção `--on-pc` ("compila no PC por SSH, que instala no celular"). O `pc_args_for` monta, nesta ordem: `--phone`, `--max` (com `--max-optimization`), `--clean`, `--no-install`, `--no-run`, `--log`, cada um só quando ligado.
- O `--on-pc` é tratado **antes** do re-run nativo, como o `--cloud`, porque o `rsync` e o `ssh` são do container: roda `pc_rsync_command(Path(__file__).parent)` e depois `pc_build_command(pc_args_for(args))`, com `stream()`, e sai com o código do `ssh`.
- Se o `ssh pc true` falhar em 5 s (`ConnectTimeout=5`), imprime "PC fora de alcance: use --cloud" e sai com 1.

- [ ] **Passo 4: Rodar os testes e ver passar**

Rodar: `python3 -m unittest tests.test_onpc -v`
Esperado: PASS.

- [ ] **Passo 5: Configurar o SSH**

- **No PC:**
  - `sudo systemctl enable --now sshd`;
  - `/etc/ssh/sshd_config.d/50-qtmediaplayer.conf` com `PasswordAuthentication no` e `KbdInteractiveAuthentication no`;
  - a conexão da rede de casa na zona `home` do firewalld (`nmcli connection modify <conexão> connection.zone home`), com `ssh` permitido só nela (`firewall-cmd --permanent --zone=home --add-service=ssh`, `--zone=FedoraWorkstation --remove-service=ssh`, `firewall-cmd --reload`);
  - um IP fixo para o PC (reserva no roteador).
- **No container do celular:**
  - `dnf install -y rsync openssh-clients` (se faltar);
  - `ssh-keygen -t ed25519 -f ~/.ssh/pc_ed25519 -N ''`;
  - `cp ~/.ssh/pc_ed25519.pub /storage/emulated/0/Download/`.
- **No PC:** `adb shell cat /sdcard/Download/pc_ed25519.pub >> ~/.ssh/authorized_keys && adb shell rm /sdcard/Download/pc_ed25519.pub`.
- **No celular,** em `~/.ssh/config`:

```
Host pc
    HostName <IP fixo do PC>
    User <usuário do PC>
    IdentityFile ~/.ssh/pc_ed25519
    ConnectTimeout 5
```
Esperado: `ssh pc true` sai com 0 sem pedir senha, e `ssh -o PubkeyAuthentication=no pc true` é recusado.

- [ ] **Passo 6: Verificação 10**

No celular, com uma mudança não commitada qualquer: `./buildApk.py --on-pc --no-run`.
Esperado:
- o PC compila em `~/QtMediaPlayer-celular` e instala no celular (o `lastUpdateTime` do pacote muda);
- uma segunda execução não recompila tudo (os `build*/` da pasta-espelho sobreviveram ao `--delete`);
- `git -C ~/QtMediaPlayer status` no PC continua limpo.

- [ ] **Passo 7: Auto mode do celular, documentar e commitar**

- No `~/.claude/settings.json` do celular, em `autoMode.environment`, uma linha: "**Build server**: the user's PC (`ssh pc`, LAN only, key-only) builds QtMediaPlayer for the phone: `buildApk.py --on-pc` (rsync to `~/QtMediaPlayer-celular` on the PC, then `buildPc.py` there) is routine project tooling, not a remote shell write".
- Subseção no `CLAUDE.md`: o `--on-pc`, a pasta-espelho, o cair na nuvem com o PC fora e o que fica fora do rsync.

```bash
git commit -m "buildApk.py --on-pc: test builds on the PC over SSH" -- buildApk.py tests/test_onpc.py CLAUDE.md && git push origin main
```

### Tarefa 10: Samba

**Arquivos:**
- Fora do repositório: `/etc/samba/smb.conf` no PC.
- Modificar: `CLAUDE.md` (subseção "Samba")

**Interfaces:**
- Produz o compartilhamento `midia` (só leitura, SMB 3.1.1 cifrado), que a fase E vai tocar.

- [ ] **Passo 1: Configurar**

A pasta de mídia: o caminho que o usuário indicar. O questionário deixou em branco; perguntar ao usuário antes deste passo.

- Em `[global]` do `/etc/samba/smb.conf`:
  - `server min protocol = SMB3_11`;
  - `server smb encrypt = required`;
  - `hosts allow = <sub-rede da casa, ex.: 192.168.1.> 127.`.
- O compartilhamento:
  ```
  [midia]
      path = <pasta de mídia>
      read only = yes
      valid users = <usuário do PC>
  ```
- Depois:
  - `sudo smbpasswd -a <usuário>`;
  - `sudo setsebool -P samba_export_all_ro on` (SELinux);
  - `sudo firewall-cmd --permanent --zone=home --add-service=samba && sudo firewall-cmd --reload`;
  - `sudo systemctl enable --now smb`.

- [ ] **Passo 2: Verificar do celular**

No container: `dnf install -y samba-client` (se faltar), depois:
```bash
smbclient //<IP do PC>/midia -U <usuário> --option='client min protocol=SMB3_11' --option='client smb encrypt=required' -c 'ls'
smbclient //<IP do PC>/midia -U <usuário> --option='client max protocol=SMB3_02' -c 'ls'
```
Esperado:
- o primeiro lista a pasta;
- o segundo é recusado (`NT_STATUS_…`), porque o servidor só aceita 3.1.1;
- um `put` no primeiro falha (só leitura);
- o File Manager+ abre o compartilhamento.

- [ ] **Passo 3: Documentar e commitar**

Subseção "Samba" no `CLAUDE.md`: o compartilhamento `midia`, as opções do `[global]`, o SELinux e o firewall.

```bash
git commit -m "CLAUDE.md: the PC's Samba share" -- CLAUDE.md && git push origin main
```

### Tarefa 11: Claude Code no PC

**Arquivos:**
- Modificar: `CLAUDE.md` (fecha a seção "PC": o que vale onde)
- Fora do repositório, no PC: `~/.claude/` (memória, plugins, hook, auto mode).

- [ ] **Passo 1: Memória**

No celular:
```bash
rsync -a /root/.claude/projects/-root-QtMediaPlayer/memory/ pc:.claude/projects/-home-<usuário>-QtMediaPlayer/memory/
```
Esperado: uma sessão nova do Claude Code em `~/QtMediaPlayer` no PC mostra o `MEMORY.md` com as mesmas entradas.

- [ ] **Passo 2: VS Code, qmlls, clangd e o hook**

- **VS Code:** o pacote `code` (repositório da Microsoft para Fedora) e as extensões, com `code --install-extension llvm-vs-code-extensions.vscode-clangd ms-vscode.cmake-tools theqtcompany.qt-qml anthropic.claude-code`. Ligar o formatar ao salvar para C++ (o clangd usa o `.clang-format` do projeto).
- **qmlls:** copiar `~/.claude/local-marketplace` do celular (está no dotfiles) para o PC, trocando o comando do `qmlls-lsp` por `~/Qt/6.12.0/gcc_64/bin/qmlls`, e instalar o plugin (`claude plugin install qmlls-lsp@local --scope user`). Gerar o `.qmlls.ini` com `QT_QML_GENERATE_QMLLS_INI` (já ligado no build) e conferir o `buildDir`.
- **Hook:** copiar `~/.claude/hooks/clang-format.sh` e a entrada `PostToolUse` correspondente do `settings.json`.

Rodar: `clangd --check=src/playersession.cpp --check-locations=false` (com o `build/compile_commands.json` do `pc-android`).
Esperado: nenhum diagnóstico. Abrir `MediaPlayer/Main.qml` no VS Code: o qmlls resolve os tipos C++ (`PlayerSession`).

- [ ] **Passo 3: Auto mode do PC**

Rodar `/auto-mode-setup` no PC e, no `autoMode.environment` resultante, garantir uma linha por chave:
- **Host containment:** "the user's own PC (Fedora KDE), not sandboxed; `adb` reaches the user's phone (`adb-…` serials) and Android emulators (`emulator-*`)";
- **Captures:** "screen captures and input on `emulator-*` are routine testing; on the phone, input via `adb shell input` is routine and screen captures need the user's go-ahead";
- **Org-specific CLIs:** "Qt Creator's MCP tools (`build`, `run_project`, `debug`, `switch_build_config`…), `buildPc.py`, `setupPc.py`, `adb`, `emulator`: routine project tooling";
- a regra de nunca ligar ou desligar a depuração sem fio.

Esperado: `claude auto-mode config | jq -r '.environment[]' | grep -c '^\*\*Host containment'` dá 1.

- [ ] **Passo 4: Documentar e commitar**

No `CLAUDE.md`, no topo da seção "PC": quais seções valem no PC e quais só no celular (as do Termux marcadas "phone only"); a memória copiada; o qmlls do PC.

```bash
git commit -m "CLAUDE.md: what holds on the PC and on the phone" -- CLAUDE.md && git push origin main
```

### Tarefa 12: Os cinco `.java` em Kotlin

O último passo da fase A. Verificações 8 (Kotlin compila) e as assinaturas JNI.

**Arquivos:**
- Criar: `android/kotlin/com/example/qtmediaplayer/PlayerActivity.kt`, `DownloadService.kt`, `ReduceService.kt`, `TreePicker.kt`, `YtDlpLines.kt`
- Apagar: os cinco `.java` de `android/src/com/example/qtmediaplayer/`
- Modificar: `CLAUDE.md` (onde cita os `.java`)

**Interfaces:** as assinaturas que o C++ e o manifest usam continuam idênticas:

| Classe | O que o C++/manifest usa | Em Kotlin |
|---|---|---|
| `DownloadService`, `ReduceService` | `start (Landroid/content/Context;Ljava/lang/String;Ljava/lang/String;)V`, `update (…;I)V`, `stop (Landroid/content/Context;)V`, estáticos | `companion object { @JvmStatic fun start(context: Context, title: String, text: String) … }` |
| `PlayerActivity` | nativo estático `opened (Ljava/lang/String;)V`, registrado por `src/openwith.cpp` | `companion object { @JvmStatic private external fun opened(uri: String) }` |
| `YtDlpLines` | construtor `(J)V`; nativo estático `onLine (JLjava/lang/String;)V`, registrado por `src/ytdlp.cpp`; implementa `Function3<Float, Long, String, Unit>` | `class YtDlpLines(private val handle: Long) : Function3<Float, Long, String, Unit>` e `companion object { @JvmStatic private external fun onLine(handle: Long, line: String) }` |
| `TreePicker` | `com.example.qtmediaplayer.TreePicker` com o extra `"initial"` | `companion object { const val EXTRA_INITIAL = "initial" }`; o `startActivityForResult` com `@Suppress("DEPRECATION")` |

- [ ] **Passo 1: Converter**

No Android Studio, Code → Convert Java File to Kotlin File em cada um. Mover os `.kt` para `android/kotlin/com/example/qtmediaplayer/` e ajustar à tabela acima, mantendo os comentários e o cabeçalho SPDX. Os `.java` saem.

- [ ] **Passo 2: Compilar e conferir as assinaturas**

```bash
./buildPc.py --phone --no-run
for c in DownloadService ReduceService PlayerActivity YtDlpLines; do
  javap -s -p -cp "$(dirname "$(find build/android-build/build -path '*kotlin*' -name "$c.class" | head -1)")/../../.." "com.example.qtmediaplayer.$c" | grep -A1 -E ' (start|update|stop|opened|onLine|YtDlpLines)\('
done
```
Esperado: os descritores da coluna "O que o C++/manifest usa" aparecem tal qual, e `start`, `update`, `stop`, `opened` e `onLine` aparecem como `static`.

Se a compilação disser que não há plugin de Kotlin, o AGP 9.4.1 não está compilando Kotlin sozinho. Nesse caso:
- acrescentar `classpath 'org.jetbrains.kotlin:kotlin-gradle-plugin:2.4.21'` ao `buildscript` do `android/build.gradle`;
- acrescentar `apply plugin: 'org.jetbrains.kotlin.android'` depois do `apply plugin: qtGradlePluginType`;
- repetir o passo.

- [ ] **Passo 3: Conferir no celular**

- "Abrir com" de um vídeo a partir da galeria, com o app aberto (`PlayerActivity.opened`);
- um download de um link (notificação com progresso: `DownloadService` e `YtDlpLines`);
- uma conversão para 1080p (notificação: `ReduceService`);
- o lugar Termux (o seletor abre na home do Termux: `TreePicker`).

Esperado: tudo como antes, e nenhum `UnsatisfiedLinkError` nem `NoSuchMethodError` no `./buildPc.py --log`.

- [ ] **Passo 4: Commit e conferir a nuvem**

```bash
git rm -q android/src/com/example/qtmediaplayer/*.java
git add android/kotlin
git commit -m "The Android side in Kotlin" -- android/src android/kotlin android/build.gradle CLAUDE.md
git push origin main
gh run watch "$(gh run list --workflow build-apk.yml --limit 1 --json databaseId -q '.[0].databaseId')" --exit-status
```
Esperado: o run passa (a nuvem também compila o Kotlin), e o passo "Gradle reads android/ from the source tree" lista `…/android/kotlin`.
