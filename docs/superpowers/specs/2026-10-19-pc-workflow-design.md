# Fase A: o QtMediaPlayer no PC novo

- **Data:** 2026-10-19
- **Situação:** as seções foram aprovadas na conversa, e os pontos em aberto foram respondidos no questionário (`2026-10-19-pc-workflow-questionario.md`, respondido em 2026-10-20). Aguarda a aprovação final para o plano de implementação.
- **Depois dele:** o plano de implementação, e a execução quando o PC chegar.

## Objetivo

Quando o PC novo chegar (Ryzen 9 5900XT, x86_64, Linux), o projeto passa a ser feito principalmente nele. O celular continua sendo o aparelho de teste e de uso. Os builds deixam de esquentar o celular e de morrer por falta de memória.

**O que o usuário pediu:**
- Qt Creator para editar, compilar, rodar e depurar, com os AVDs dele.
- VS Code também, para C++ e QML.
- Android Studio para Kotlin, Gradle e Maven, e para o pareamento Wi-Fi com o celular.
- Claude Code no VS Code, no terminal e no Qt Creator pelo MCP.
- Testes no celular e no emulador.
- Depuração por Wi-Fi, e USB depois de descobrir como liberar no OPPO.
- Builds disparados do celular rodando no PC por SSH, e Samba para trocar arquivos.

**Critérios de sucesso:**
1. Uma mudança em C++ ou QML vai do editor ao app aberto no celular ou no emulador em cerca de um minuto (build incremental).
2. Uma mudança só em Java ou Kotlin vai do Android Studio ao aparelho sem recompilar o C++.
3. Claude Code consegue sozinho compilar, instalar, abrir, tocar na tela e capturar a tela do emulador, e ler o logcat.
4. Do celular, um `ssh` compila no PC e instala no celular, inclusive mudanças ainda não commitadas.
5. clangd, qmlls e o Android Studio abrem o projeto sem erros.
6. O APK instalado pelo PC atualiza o app do celular no lugar: mesma assinatura, sem perder a playlist, as posições e os ajustes.

## Fases

| Fase | O quê | Documento |
|---|---|---|
| **A** | Ambiente de trabalho no PC (este documento) | este |
| **B** | Versão para PC (Linux) do app | próprio, depois de A |
| **C** | O ambiente atual (Termux, Fedora e Claude Code) dentro de um emulador no PC | próprio, depois de A |
| **D** | O PC como servidor de vídeo: os vídeos do disco do PC recodificados (NVDEC → NVENC, 1080p H.264) e transmitidos em HLS para o celular | próprio, depois do spike de B |
| **E** | SMB no app, como o VLC: navegar e tocar os compartilhamentos do PC direto pelo celular | próprio; não depende do PC |
| **F** | Port para Windows | próprio, ordem a definir |

**Ordem** (questionário): A (com o job `linux` na nuvem), B, C, D, E. A F ainda não tem lugar na fila.

**Já decidido para B:**
- Todo uso de JNI fica atrás de `#ifdef Q_OS_ANDROID`. Hoje os 16 arquivos de `src/` que usam JNI entram em todo build e já têm guardas (o `framegrabber.cpp` inteiro está num `#ifdef … #else` com uma versão vazia), e o build do Termux, que é Linux sem Java, compila.
- O motor de redução `src/reduce/` (menos o `probe.cpp`) não usa JNI, mas usa o MediaCodec pela NDK, e hoje fica fora do Linux pelo CMake (`if(ANDROID)` em volta do `vreduce_core`), não por `#ifdef`. Na fase B se decide se continua assim ou ganha um encoder do FFmpeg no Linux.
- O yt-dlp no Linux será o yt-dlp em Python (o `ytdlp.cpp` já o roda via `QProcess`) ou o mpv (libmpv com `ytdl_hook`, que traria HD). A escolha se baseia na sessão "Protótipo mpv como engine principal".
- **Vídeo no PC: Vulkan e NVDEC** (GPU NVIDIA GeForce RTX 3060, Ampere; pedido do usuário). O NVDEC dela decodifica H.264, HEVC, VP9 e AV1, e o NVENC codifica H.264 e HEVC (AV1 só a partir da série RTX 40). Os vídeos AV1 e VP9 acima de 1080p60, que o celular não toca, tocam no PC por hardware. No Android continua OpenGL ES com MediaCodec (o Vulkan lá deixa o vídeo vermelho, ver Known issues). Então a API gráfica é escolhida por plataforma no `main.cpp`, atrás de `#ifdef`. O que se sabe e o que falta saber:
  - O backend FFmpeg do Qt 6.12 lista `cuda` entre os aceleradores de decodificação e de codificação (`QT_FFMPEG_DECODING_HW_DEVICE_TYPES` / `…_ENCODING_…`), e `vulkan` entre os "não testados pelos mantenedores" (documentação "Advanced FFmpeg Configuration"). Esse `cuda` é o nome do tipo de dispositivo no FFmpeg (`AV_HWDEVICE_TYPE_CUDA`), que o hwaccel NVDEC usa. O caminho antigo da NVIDIA são os decodificadores `*_cuvid`.
  - **FFmpeg nativo no PC** (decisão do usuário): o Qt Multimedia e o motor de redução usam o FFmpeg do sistema (o do RPM Fusion, com NVDEC e NVENC) em vez do que o Qt distribui. O plugin FFmpeg do Qt 6.12 foi compilado contra o FFmpeg 9.0.1 (libavcodec 63).
    - Se o do sistema for da mesma versão maior (9.x), basta trocar as bibliotecas do Qt pelas do sistema, o que o Qt documenta ("FFmpeg stub libraries": substituir as bibliotecas distribuídas pelas próprias).
    - Se não for, ou se compila o qtmultimedia contra o FFmpeg do sistema, ou se compila um FFmpeg 9 com NVDEC e NVENC (documentação "Building FFmpeg from source on Linux").
    - Um FFmpeg só no processo: o `src/reduce/` linka nas mesmas bibliotecas que o Qt Multimedia carrega. O mpv também usaria o FFmpeg do sistema.
  - **A conferir num spike, o primeiro passo da fase B:**
    - a versão do FFmpeg do RPM Fusion e o caminho para o Qt usá-lo (trocar as bibliotecas ou recompilar o qtmultimedia);
    - se o quadro decodificado pelo CUDA chega a uma textura Vulkan sem passar pela CPU, ou se é copiado;
    - como o mesmo vídeo 4K60 se sai no mpv (`--hwdec=nvdec`, `--gpu-api=vulkan`, ambos maduros).

    O resultado decide entre o Qt Multimedia e o mpv como motor no PC, e o yt-dlp vem junto: com o mpv, o `ytdl_hook` (HD); com o Qt Multimedia, o yt-dlp em Python.
  - **Decodificador escolhido pelo usuário** (pedido de 2026-10-20): NVDEC, Vulkan Video, VAAPI ou software, numa opção do app, com "automático" como padrão. O spike mede os três por hardware: no FFmpeg são os dispositivos `cuda`, `vulkan` e `vaapi` (na NVIDIA, o VAAPI passa pelo `nvidia-vaapi-driver`, que traduz para o NVDEC); no mpv, `--hwdec=nvdec`, `vulkan` e `vaapi`.
  - **Áudio no Linux** (pedido de 2026-10-20): **surround virtual** para fones, ou seja, 5.1 e 7.1 convertidos para estéreo binaural por HRTF (o filtro `sofalizer` do FFmpeg, ou o do mpv por `--af=lavfi=[sofalizer]`, com um arquivo SOFA), e **Dolby Atmos**. Sobre o Atmos, o que se sabe: o FFmpeg decodifica o E-AC-3 e o TrueHD, mas só a base de canais (5.1 ou 7.1), não os objetos do Atmos, que são proprietários. O Atmos completo só chega a um receptor (AVR) por HDMI em *passthrough* (o mpv faz isso com `--audio-spdif=eac3,truehd`), e o "Dolby Atmos para fones" é um produto da Dolby que não existe para Linux. A conferir no spike: o que o PipeWire do PC oferece de passthrough e de espacialização.
  - O `MediaInfo` nomeia o decodificador pelos nomes do MediaCodec. No PC ele passa a dizer NVDEC/CUDA ou software.
  - **No PC a pergunta "reduzir?" ao abrir um vídeo pesado não aparece.** A RTX 3060 decodifica 4K60 com folga, e o limite de 1080p60 (`vreduce::fits`) é o do decodificador do celular. O `heavyVideoOpened` e o `ReduceManager::shouldAsk` passam a valer só no Android.
  - **A redução no PC serve só para converter vídeos para o celular** (questionário), muito mais rápido do que no próprio celular: decodifica pelo NVDEC e codifica com `h264_nvenc`, trocando só o `encode_mediacodec.cpp` por um codificador FFmpeg.

**Já decidido para D:** os vídeos ficam no disco do PC. O celular os assiste pela rede, recodificados no PC para o que o decodificador do celular toca (1080p60 H.264, cerca de 8 Mbit/s em vez dos 50 ou mais do original) e servidos em HLS, que o FFmpeg do Qt no Android tem (DASH não). **Servidor próprio, pequeno, integrado ao app** (questionário; o Jellyfin ficou de fora): lista as pastas do PC por HTTP e, ao pedir um vídeo, chama o FFmpeg nativo com `h264_nvenc` e `-f hls`. No celular, um lugar "PC" no navegador de arquivos. Restrito à rede local, com token.

**Já decidido para E:** o app ganha um lugar SMB no navegador de arquivos, para tocar os vídeos de um compartilhamento sem copiar, como o VLC. **O único servidor é o PC**, com usuário e senha (questionário). Vídeos até 1080p60 tocam direto; os mais pesados continuam esbarrando no decodificador do celular, e para eles serve a fase D. **Protocolo: SMB 3.1.1 com criptografia** (pedido do usuário): as duas bibliotecas abaixo falam 3.1.1 (a smbj traz o 3.1.1 entre os dialetos e cifra com `withEncryptData(true)`, que vem desligado; a libsmb2 cifra desde a 4.0, com `smb3_set_seal`), e o AES-GCM usa as instruções de AES dos núcleos do celular. **Uma biblioteca por plataforma** (decisão do usuário), cada uma atrás do seu `#ifdef`:
- **Celular: smbj** (Apache-2.0) num `DocumentsProvider` em Kotlin dentro do app, que expõe o compartilhamento como árvore `content://`. Todo o app já trata árvores `content://` (o lugar Termux): listagem numa consulta, reprodução, miniaturas pelo `MediaMetadataRetriever`, redução pelo `QFile`, copiar e colar. Leitura com seek por `StorageManager.openProxyFileDescriptor`. Senha no Android Keystore e cifra com `withEncryptData(true)`. Outros apps também veem o compartilhamento no seletor do sistema. Seria o primeiro componente em Kotlin.
- **Linux (com a fase B): libsmb2** (LGPL-2.1, a biblioteca do VLC; vcpkg 6.2, triplet `x64-linux`) em C++: um `QIODevice` para o `QMediaPlayer::setSourceDevice`, a listagem `smb://` no `FileBrowser`, as miniaturas pelo `FrameGrabber` do Linux (que a fase B escreve com o FFmpeg). Senha no chaveiro do sistema (libsecret ou KWallet) e cifra com `smb3_set_seal`. Como o único servidor é o próprio PC, cujos vídeos são locais para ele, o SMB no app do Linux não tem uso por enquanto e fica para quando houver outro servidor. **A libsmb2 só entra depois de uma correção dos CVEs** (questionário). Plano B sem código: os compartilhamentos que o desktop monta (GVFS, KIO).
- **Versões (pesquisa de 2026-10-19):**
  - o SMB 3.1.1 continua sendo o dialeto mais alto, também no Windows Server 2025. A novidade recente é o transporte QUIC (SMB over QUIC), não um dialeto novo;
  - **smbj 0.15.0** (2026-08-22): dialetos até 3.1.1, cifra a ligar. Não foi encontrado suporte a QUIC;
  - **libsmb2 6.2**, a última versão lançada (o `master` segue com commits): 3.1.1 com assinatura, cifra desde a 4.0, sem QUIC. **Tem CVEs de 2026-10-14** (CVE-2026-110712 a 110714: leitura fora dos limites e underflow ao decodificar respostas do servidor), sem correção lançada até esta data. Com 3.1.1 cifrado não há como alguém interceptar no meio do caminho, e o risco que sobra é um servidor malicioso; mesmo assim, usar um commit corrigido (porta overlay no vcpkg) quando sair;
  - **Samba 4.24** (2026-03-18) no servidor: SMB3_11 e cifra, e desde a 4.23 SMB3 sobre QUIC (`server smb transports = +quic`). Como nenhum dos dois clientes do app fala QUIC, o acesso de fora de casa continua dependendo de VPN.
- **Em comum:** o lugar SMB e a lista de servidores em QML, e o modelo em C++ com os servidores salvos. Só a parte que fala o protocolo muda.

**Já decidido para C:** o propósito é **continuar usando o Claude Code do jeito de hoje** (Termux e Fedora), no PC (questionário). O build do Termux (`buildApk.py`) continua mantido, para o celular e para a fase C. O emulador num PC x86_64 só é rápido com imagens x86_64. O Termux e o Fedora serão x86_64, reinstalados pelo `install.sh` do `claude-termux-dnf` (adaptado). O rootfs aarch64 atual não é copiado.

**Já decidido para F (Windows):**
- **Vulkan também no Windows, o mesmo motor do Linux** (decisão do usuário em 2026-10-20: "vamos deixar mais unificado, senão vai ficar muito difícil de programar"). O Qt Quick desenha em Vulkan pelo RHI, e o vídeo vem do mesmo FFmpeg da fase B, com os mesmos decodificadores à escolha: Vulkan Video (o dispositivo `vulkan` do FFmpeg, cujo quadro já nasce como imagem Vulkan) ou NVDEC (`cuda`), mais software. Assim, Linux e Windows diferem só no que é do sistema (caminhos, SMB nativo), não na reprodução nem na interface.
- **O LAV sai do plano** pelo mesmo motivo. Ele é um filtro DirectShow que entrega quadros DXVA2/D3D11: usá-lo exigiria um motor de reprodução próprio no Windows (um grafo DirectShow, como o MPC-HC) e passar cada quadro D3D11 para o Vulkan por memória compartilhada (`VK_KHR_external_memory_win32`), um segundo caminho só para o Windows. Antes ele era o decodificador da F (pedido de 2026-10-20; o usuário mantém um fork em `JoaoRoch4/LAVFilters`, ao lado do `MediaPlayerMPC`).
- **SMB nativo:** o Windows abre `\\pc\compartilhamento` como um caminho comum, então o lugar SMB no Windows não precisa de biblioteca.
- A API gráfica no Windows é Vulkan, como no Linux (era D3D11 ou D3D12 até 2026-10-20); só o Android fica no OpenGL ES, por causa do `ExternalOES` do MediaCodec.

## 1. O que é instalado no PC

**Fedora** (a versão estável mais recente) com **KDE Plasma**, **32 GB** de RAM e SSD NVMe com espaço de sobra (questionário).

- **Pacotes do sistema:**
  - `cmake`, `ninja-build`, `clang` (o **compilador de todos os builds**, pedido do usuário: no Linux desktop, com a libstdc++, porque os binários do Qt `gcc_64` usam a libstdc++; o `gcc_64` é só o nome da pasta do Qt), `clang-tools-extra` (o clangd e o clang-format do PC; a regra de não instalar esse pacote vale só para o container proot);
  - `git`, `gh`, `python3`, `rsync`, `java-25-openjdk-devel`;
  - o grupo `@virtualization`, com o usuário no grupo `kvm`;
  - as regras udev do adb;
  - `openssh-server` e `samba`;
  - o driver proprietário da NVIDIA (RPM Fusion, `akmod-nvidia`) e o Vulkan. O emulador usa a GPU do PC para desenhar, e a fase B usa NVDEC e Vulkan.
- **Qt 6.12.0 pelo instalador oficial do Qt** (com conta Qt; escolha do usuário no questionário) em `~/Qt`:
  - Desktop `gcc_64`, que serve de host do Android e da fase B;
  - Android arm64-v8a e x86_64;
  - os módulos Qt Multimedia, Qt Image Formats e Qt Shader Tools;
  - o Qt Creator mais recente, do mesmo instalador, com a extensão **MCP Server** ativada.

  A nuvem continua no `aqtinstall`. A versão do Qt tem de ser a mesma nos dois (a regra das versões em sintonia), e o Maintenance Tool do instalador é quem atualiza o PC.
- **Android Studio** estável mais recente, instalado e atualizado pelo **JetBrains Toolbox**. O SDK fica em `~/Android/Sdk`, compartilhado com o Qt Creator:
  - a plataforma `android-37.1`, o build-tools `37.0.0` e o NDK `29.0.14206865` oficial (sem os remendos do Termux);
  - o platform-tools, o emulador e uma imagem x86_64 com Google APIs.

  A configuração "Gradle JDK" fica no 25.
- **vcpkg** clonado em `~/vcpkg` (precisa conter o `builtin-baseline` do manifesto), com o host triplet `x64-linux` e os alvos `arm64-android` (celular) e `x64-android` (emulador). O cache de binários fica em `~/.cache/vcpkg`.
- **OpenSSL da KDAB** em `~/android_openssl`, num checkout esparso no commit `b71f147`, com `ssl_3/arm64-v8a`, `ssl_3/x86_64` e `ssl_3/include`.
- **VS Code** com as extensões clangd, CMake Tools e Qt Qml (que traz o qmlls), e o clang-format ao salvar.
- **Claude Code** instalado direto no PC.
- **A chave de assinatura do celular:** a `~/.android/debug.keystore` do Termux é copiada para o `~/.android/` do PC por USB, adb ou ssh, **nunca pelo GitHub**. Ela é a chave de debug padrão do Gradle e do Android Studio e é a que o Qt Creator e o `buildPc.py` usam para assinar. Sem ela, o Android recusa a atualização e seria preciso desinstalar o app, perdendo os dados.

As versões ficam iguais às do celular e da nuvem, e sobem juntas (a regra das versões estáveis mais recentes).

## 2. Ferramentas, presets e scripts

| Quem | Para quê |
|---|---|
| **Qt Creator** (usuário) | Ferramenta principal: editar C++/QML, compilar, criar e ligar AVDs, instalar, depurar C++ (LLDB) e QML |
| **VS Code** (usuário e Claude Code) | Editor de C++/QML no mesmo `build/`, e onde roda a extensão do Claude Code |
| **Android Studio** (usuário) | Kotlin, Gradle, Maven, Logcat, depurador Java/Kotlin, pareamento Wi-Fi (seção 3) |
| **Terminal: `buildPc.py`, `adb`** (Claude Code e usuário) | O caminho por linha de comando, para tudo que o Claude Code faz sem cliques |
| **MCP do Qt Creator** (Claude Code) | Trocar a configuração de build, compilar, ler erros, rodar e depurar no próprio Qt Creator |

### Presets (`CMakePresets.json`, versionado)

- **Oculto, comum a todos os presets de Android:** gerador Ninja, a toolchain do vcpkg com o `qt.toolchain.cmake` encadeado, o build-tools `37.0.0` e o host triplet vindo do preset. O `android-ci` e o `android-ci-max` passam a herdar dele sem mudar de comportamento.
- **`pc-android`:** celular, só `arm64-v8a`, `RelWithDebInfo` (APK depurável, com código otimizado e símbolos), em `build/`, onde o clangd e o qmlls o acham sem configuração.
- **`pc-emulator`:** AVD, só `x86_64`, `RelWithDebInfo`, em `build-emulator/`. Fica num diretório separado porque trocar de ABI exige reconfigurar, e um APK com as duas ABIs levaria o FFmpeg x86_64 (cerca de 40 MB) para o celular à toa.
- **`pc-android-debug`** e **`pc-emulator-debug`:** os mesmos em `Debug`, para depurar linha a linha (questionário: as duas opções), em `build-debug/` e `build-emulator-debug/`.
- **`pc-android-max`:** o APK final, `Release`, `arm64-v8a`, com as otimizações do `android-max` (ThinLTO com cache, `-O3 -mtune=cortex-a73`, `--icf=all`, QML compilado para C++), em `build-max/`.
- **`pc-linux`:** reservado para a fase B.

Os caminhos vêm de variáveis de ambiente: `QT_BASE` (`~/Qt/6.12.0`; os presets montam `android_arm64_v8a`, `android_x86_64` e `gcc_64` a partir dela), `ANDROID_HOME`, `ANDROID_NDK_HOME`, `VCPKG_ROOT` e `ANDROID_OPENSSL_ROOT`. Elas ficam em `~/.config/environment.d/qtmediaplayer.conf`, que a sessão gráfica carrega. Assim o Qt Creator, o VS Code e o Android Studio abertos pelo menu também as recebem, o que não acontece com o `.bashrc`.

### Qt Creator

- **Kits:** os Qt para Android arm64 e x86_64 e o desktop, detectados em `~/Qt`. Em Preferences → SDKs → Android ficam o SDK, o NDK r29 e o JDK 25. Os presets aparecem como configurações de build.
- **AVDs:** criados no próprio Qt Creator (Preferences → Devices → Add → Android Device), com imagem x86_64, Google APIs e API 37. São dois (questionário): um com o perfil da tela do OPPO (720 × 1604) e um Pixel padrão.
- **Assinatura:** no passo "Build Android APK", *Sign package* aponta para a `debug.keystore` copiada do celular.
- **MCP:** a extensão MCP Server abre um servidor SSE em `127.0.0.1:3001`, registrado no `.mcp.json` do projeto como `qtcreator`. No celular, onde o Qt Creator não roda, a entrada só falha ao conectar. Ferramentas usadas: `list_build_configs`, `switch_build_config`, `build`, `get_build_status`, `list_issues`, `run_project` e `debug`. O MCP não escolhe dispositivo, não liga AVD e não lê o logcat: isso fica com o terminal.
- **Não compilar o mesmo diretório ao mesmo tempo:** se o Qt Creator está compilando `build/`, o Claude Code usa `build-emulator/` ou espera (`get_build_status`).

### `setupPc.py` (uma vez, repetível)

Python só com a biblioteca padrão, dentro do projeto. Instala ou confere, nesta ordem:
1. Os pacotes do sistema que faltam. Ele só imprime o `sudo dnf install …` e não roda `sudo` sozinho.
2. Se o Qt 6.12.0 (desktop, Android arm64 e x86_64, com os módulos) e o Qt Creator estão em `~/Qt`. Ele não instala o Qt, só aponta o que falta escolher no instalador oficial.
3. Os pacotes do SDK pelo `sdkmanager`.
4. Os clones do vcpkg e do OpenSSL da KDAB.
5. O `environment.d`.
6. A presença da `debug.keystore` e o fingerprint dela, comparado ao do APK instalado no celular (`apksigner verify --print-certs`).

### `buildPc.py` (o dia a dia)

Python só com a biblioteca padrão, dentro do projeto, no espírito do `buildApk.py` mas sem o que é específico do celular quente (boost, congelar apps, temperatura).

- **`--phone`** (padrão), **`--emulator [--avd NOME]`** e **`--max`** (o APK final, assinado com `apksigner`).
- **`--no-install`**, **`--no-run`**, **`--log`** (logcat filtrado pelo pid do app) e **`--clean`**.
- **Configura** só quando o cache não existe ou o `CMakePresets.json` mudou. **Compila** com jobs pelo número de núcleos, limitados pela memória livre.
- **Celular:**
  - usa a conexão do servidor adb único (porta 5037, a mesma do Qt Creator e do Android Studio);
  - sem conexão, procura a porta pelo `adb mdns services` e faz `adb connect`;
  - **nunca liga ou desliga a depuração sem fio** (isso derruba o Shizuku) e **nunca roda `adb kill-server`**.
- **Emulador:** liga o AVD (`emulator -avd`) se estiver desligado e espera `sys.boot_completed`.

### Conexão com o celular

- **Wi-Fi:** o Android Studio pareia uma vez pelo QR (Device Manager → *Pair Devices Using Wi-Fi*). O pareamento fica na chave do adb (`~/.android/adbkey`) e vale para todas as ferramentas.
- **USB:** verificação do primeiro dia no OPPO A5 com ColorOS 16:
  - ativar as Opções do desenvolvedor (tocar 7 a 10 vezes no número da versão);
  - Sistema e atualização → Opções do desenvolvedor → Depuração USB;
  - "Disable system optimization", o antigo "Desativar monitoramento de permissões", que só aparece com o sistema em inglês.

  Não foi encontrada fonte dizendo que o ColorOS exige conta para a depuração USB. Se pedir, é a conta OPPO/HeyTap, que é gratuita.
- **Verificação de desenvolvedor do Google** (no Brasil desde 2026-09-30): instalações pelo ADB não precisam de registro, e o projeto sempre instala pelo ADB. O instalador do Android continua proibido (Play Protect e, agora, essa verificação).

## 3. Android Studio

- **Abre** o `build/android-build` (ou o `build-emulator/android-build`) como projeto Gradle. Esse diretório só existe depois do primeiro build pelo CMake.
- **A pasta `android/` se divide em três partes, cada uma tratada de um jeito:**

| Parte | Como fica | Por quê |
|---|---|---|
| Java (`android/src`) e Kotlin (nova `android/kotlin`) | O Gradle compila **dos arquivos reais** | O `androiddeployqt` só copia esses arquivos, sem alterar |
| Dependências do Maven e a lógica do Gradle que é do projeto | Saem do `build.gradle` para um novo `android/qtmediaplayer.gradle`, aplicado por `apply from:` a partir do caminho real | Editar dependências no Android Studio mexe no arquivo real; basta sincronizar o Gradle |
| `AndroidManifest.xml` e `res/` | Continuam pela cópia: edita-se em `android/` e roda um build pelo CMake | O `androiddeployqt` reescreve os dois (preenche o manifest, gera `res/values/libs.xml`); usar os reais duplicaria recursos |

- **Mecanismo:** o CMake grava `android-build/qtmediaplayer-source.properties` com o caminho de `android/` na fonte. O `build.gradle` lê esse arquivo quando ele existe e, sem ele, usa as cópias, então a nuvem e o Termux continuam funcionando. O `build.gradle` fica só com a parte do template do Qt, e a re-sincronização a cada versão do Qt fica menor.
- **Kotlin:**
  - o código novo do lado Android vai em `android/kotlin/`; o AGP 9 compila Kotlin sem plugin extra, o que é confirmado no primeiro dia;
  - **os cinco `.java` são convertidos para Kotlin de uma vez** (questionário), como último passo da fase A, depois que o Android Studio estiver editando os arquivos reais: `PlayerActivity`, `ReduceService`, `DownloadService`, `TreePicker` e `YtDlpLines`. Os métodos que o C++ chama mantêm o nome e a assinatura JNI, e o `YtDlpLines` mantém o método nativo registrado por `registerNativeMethods`;
  - o Kotlin que o C++ chama usa `@JvmStatic` e `external fun`, para as assinaturas JNI ficarem iguais às de hoje.
- **O ciclo:**
  - mudou só Java ou Kotlin: Run no Android Studio (Gradle com as bibliotecas C++ já prontas em `libs/`, assinado com a chave copiada) e instalação em segundos;
  - mudou C++, QML, o manifest ou `res/`: build pelo Qt Creator, pelo `buildPc.py` ou pelo MCP, e depois só sincronizar o Gradle no Android Studio.
- **No Android Studio também:** o Logcat (`package:com.example.qtmediaplayer`), o depurador Java/Kotlin e o Device Manager.

## 4. Testes

| Trabalhando de… | Testes de build | Nuvem |
|---|---|---|
| **PC** | Locais: build, emulador, celular | CI automático a cada push |
| **Celular** | **No PC por SSH** (seção 5); com o PC desligado ou fora de alcance, na nuvem | CI automático a cada push |

- **Na nuvem, a cada push:**
  - o `build-apk.yml` atual (APK max e qmllint);
  - um **job `linux`** novo, que compila a versão desktop (preset `linux-ci`) com o `gcc_64` que o workflow já instala como host, mais as bibliotecas do vcpkg em `x64-linux` com cache próprio. Ele garante os `#ifdef Q_OS_ANDROID`: JNI sem guarda quebra esse build. Não depende do PC e pode entrar antes dele chegar;
  - um passo de `clang-format --dry-run --Werror` (o estilo Google do projeto).
- **No emulador** (o Claude Code sozinho): interface, gavetas, menus, permissões e "Abrir com".
  - toques por `adb -s emulator-5554 shell input`, tela por `adb -s emulator-5554 exec-out screencap -p`, logcat;
  - capturar a tela do emulador é liberado, e a do celular continua pedindo confirmação;
  - os testes no Xvfb continuam também (questionário), para o build Linux (Termux:X11 hoje, a versão desktop na fase B).
- **No celular:** o que o emulador não reproduz. Vídeo por hardware (`c2.qti`), a redução para 1080p, desempenho, calor, gestos reais e o ColorOS.
- **O APK final:** `buildPc.py --max` no PC (ou, do celular, pelo SSH). O `buildApk.py --max-optimization` no próprio celular fica para quando o PC não estiver disponível.
- **Testes automatizados:** continuam sem nenhum. Qt Quick Test seria um projeto à parte.

## 5. Celular ↔ PC

- **Git:** um repositório (`qtmobilemedia`, `main`) e dois clones de trabalho (`/root/QtMediaPlayer` no celular e o do PC). `git pull --rebase` ao começar num aparelho, commit e push antes de trocar.
- **Servidor de build por SSH:**
  - o sshd do PC aceita só chave (a do celular em `~/.ssh/authorized_keys`), e o firewall libera só a rede local;
  - no celular, `~/.ssh/config` com o host `pc`;
  - o Claude Code do celular roda `rsync -a --delete` do clone do celular para **`~/QtMediaPlayer-celular`** no PC, sem `.git`, sem `build*/`, `.cache/`, `.qtcreator/` e sem os arquivos de trava e autosave do Emacs. Depois roda `ssh pc 'cd ~/QtMediaPlayer-celular && ./buildPc.py --phone'`;
  - o PC compila e instala no celular pelo adb Wi-Fi dele;
  - a pasta-espelho não é um clone git e pode ser apagada; o celular nunca escreve onde o usuário edita.
- **Samba** (só SMB 3.1.1 e cifrado: `server min protocol = SMB3_11`, `server smb encrypt = required`; restrito à rede local): **um compartilhamento só leitura com tudo o que o app abre** (vídeos, músicas e imagens; questionário), que o SMB do app (fase E) toca e que o usuário também navega pelo File Manager+. O Samba não faz parte do build, porque o Android e o proot não montam SMB sem root.
- **`CLAUDE.md` do projeto:** ganha uma seção **PC** (presets `pc-*`, Qt Creator e MCP, Android Studio e `srcDirs`, `setupPc.py`, `buildPc.py`, SSH, emulador). As seções do Termux ficam, marcadas como "no celular".
- **Memória do Claude:**
  - ela é guardada por máquina e por caminho, então a do PC começa vazia;
  - no primeiro dia, as memórias deste projeto são copiadas do celular;
  - depois disso, o que vale nos dois aparelhos vai para o `CLAUDE.md`.
- **Claude Code no PC:**
  - os plugins do projeto vêm pelo `.claude/settings.json` versionado;
  - o `qmlls-lsp` ganha uma versão do PC (`~/Qt/6.12.0/gcc_64/bin/qmlls`);
  - o hook do clang-format é copiado.
- **Auto mode:**
  - **no PC, um `environment` próprio:** a máquina é o PC do usuário; a tela do emulador é livre e a do celular pede confirmação; as ferramentas do Qt Creator por MCP são rotina; nunca ligar ou desligar a depuração sem fio;
  - **no celular, uma linha nova:** SSH e rsync para o host `pc` (o servidor de build) para compilar o projeto são rotina.

## Verificações do primeiro dia

1. A depuração USB e o "Disable system optimization" no OPPO, e o adb vendo o celular pelo cabo.
2. O pareamento Wi-Fi pelo Android Studio, e o `buildPc.py --phone` reconectando pelo mDNS.
3. A `debug.keystore` copiada tem o mesmo fingerprint do app instalado, e uma instalação pelo PC atualiza o app sem perder dados.
4. Um kit vindo do preset `pc-emulator` compila, instala e abre o app no AVD pelo Qt Creator. Se não der, o kit carrega as variáveis do vcpkg na *Initial Configuration*, documentado no `CLAUDE.md`.
5. O `run_project` pelo MCP instala no aparelho padrão do kit. Se a janela de escolher dispositivo abrir, o usuário escolhe uma vez.
6. O Claude Code conecta ao servidor SSE do Qt Creator.
7. Os triplets `x64-android` (curl com mbedTLS, libwebp, libavif com dav1d) compilam, e o OpenSSL x86_64 da KDAB é carregado no emulador (https funcionando).
8. O AGP 9 compila um `.kt` mínimo em `android/kotlin/`, chamado do C++.
9. O `androiddeployqt` não apaga o `qtmediaplayer-source.properties`, e o Android Studio edita os arquivos reais.
10. Um build disparado do celular por SSH instala no celular.

## Riscos e pontos em aberto

- **Memória (32 GB):** Android Studio, Qt Creator e um emulador ocupam por volta de 10 GB, o que deixa espaço para cerca de 16 compilações em paralelo, não 32. O `buildPc.py` limita os jobs pela memória livre.
- **Qt pelo instalador oficial no PC e pelo `aqt` na nuvem:** duas fontes para a mesma versão; uma atualização tem de acontecer nos dois lados juntos.
- **Kits Android a partir de presets no Qt Creator:** a documentação não confirma que funcionam sem ajuste (verificação 4).
- **Assinatura do `rish pm install`** (Shizuku, usuário `shell`) diante da verificação de desenvolvedor: provavelmente isento como o ADB, sem fonte. Isso só importa no celular.
- **Fora de casa:** por enquanto só a rede local (questionário). O usuário tem o Proton VPN, mas até onde se sabe ele serve para sair para a internet, não para ligar o celular ao PC de casa; para isso seria Tailscale ou WireGuard até o PC. Fica para depois.
