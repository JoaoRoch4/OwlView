# Questionário: o QtMediaPlayer no PC novo

Perguntas que ficaram em aberto no design (`2026-10-19-pc-workflow-design.md`).

**Como responder:**
- Marque `[x]` na opção escolhida e escreva o que quiser em **Obs.**
- Pergunta deixada em branco = fico com a opção recomendada (★).
- Depois me avise: eu leio este arquivo direto da pasta Documentos.

As partes 1 e 2 decidem a fase A. As partes 3 a 5 podem ficar para depois.

---

## Parte 1: aprovar a fase A

Itens que entraram no documento sem termos conversado.

### 1.1 Tipo de build do dia a dia (`pc-android`, `pc-emulator`)
- [ x] ★ `RelWithDebInfo`: otimizado, com símbolos e depurável no Qt Creator
- [x ] `Debug`: mais lento, depuração mais fiel linha a linha
- [ ] `Release`: igual ao final, sem depurar o C++

Obs.:

### 1.2 Caminhos do Qt nos presets do PC
O `QT_ROOT_DIR` só aponta para uma ABI, e o PC usa duas (celular arm64 e emulador x86_64). A proposta é ler `QT_BASE` (`~/Qt/6.12.0`) e montar os caminhos a partir dela. A nuvem continua igual.
- [x ] ★ Aceito
- [ ] Prefiro outro jeito (descreva)

Obs.:

### 1.3 O que roda na nuvem a cada push
- [ x] ★ Job `linux` (compila a versão desktop e garante os `#ifdef` do JNI)
- [ x] ★ Passo de `clang-format` (garante o estilo Google)
- [ ] Nenhum dos dois: só o APK e o qmllint, como hoje

Obs.:

### 1.4 Testes de interface
- [ ] ★ O emulador substitui o Xvfb (eu toco, capturo a tela e comparo sozinho)
- [ x] Manter também o Xvfb

Obs.:

### 1.5 Compartilhamentos Samba no PC
- [ ] ★ Biblioteca de vídeos (só leitura), pasta de APKs (só leitura) e pasta de entrada (para mandar vídeos de teste)
- [ ] Só a biblioteca de vídeos
- [ tudo que o app abrir] Outra organização (descreva)

Caminho da biblioteca de vídeos no PC:

Obs.:

### 1.6 `setupPc.py` e os pacotes do sistema
- [ x] ★ Só imprime o `sudo dnf install …` para você rodar
- [ ] Pode rodar o `sudo` sozinho (vai pedir a senha)

Obs.:

### 1.7 Meta de tempo (editar → app aberto, build incremental)
- [ x] ★ Cerca de 1 minuto
- [ ] Outra meta:

### 1.8 APK final
- [x ] ★ No PC, com `buildPc.py --max`; no celular (`buildApk.py --max-optimization`) só sem o PC
- [ ] Sempre na nuvem (`android-ci-max`)
- [ ] Sempre no celular

Obs.:

### 1.9 Nomes
- [ x] ★ `setupPc.py`, `buildPc.py` e a pasta-espelho `~/QtMediaPlayer-celular`
- [ ] Outros nomes:

---

## Parte 2: o PC

### 2.1 Distribuição Linux
- [ x] ★ Fedora (a mesma família do container), versão:
- [ ] Ubuntu / Kubuntu
- [ ] Arch / CachyOS / EndeavourOS
- [ ] Outra:

Desktop: [ x] KDE Plasma  [ ] GNOME  [ ] outro:

### 2.2 Memória RAM
Android Studio + Qt Creator + emulador + 32 compilações juntos pedem 32 GB ou mais.
- [ ] 16 GB
- [ x] 32 GB
- [ ] 64 GB ou mais

### 2.3 Disco
Qt (3 alvos), SDK, NDK, emulador e builds ocupam por volta de 100 GB.
- [x ] SSD NVMe com espaço de sobra
- [ ] Espaço apertado (quanto?):

### 2.4 Driver da NVIDIA (RTX 3060)
- [ x] ★ Proprietário (RPM Fusion `akmod-nvidia` no Fedora; o equivalente em outra distro)
- [ ] Nouveau (aberto; sem NVDEC/NVENC e com o emulador mais lento)

### 2.5 Como instalar o Qt e o Qt Creator
- [ ] ★ `aqtinstall` (sem conta, repetível pelo script, igual à nuvem)
- [ x] Instalador oficial do Qt (pede conta Qt)

### 2.6 Como instalar o Android Studio
- [x ] ★ JetBrains Toolbox (atualiza sozinho)
- [ ] Tarball do site
- [ ] Flatpak

### 2.7 O emulador (AVD)
- [ ] ★ Perfil com a tela do OPPO (720 × 1604), imagem x86_64 Google APIs, API 37
- [ ] Um Pixel padrão
- [ x] Os dois

### 2.8 Git
- [ x] ★ Tudo no `main`, com `git pull --rebase` ao trocar de aparelho
- [ ] Um branch por funcionalidade, juntando no `main` depois

### 2.9 Acesso de fora de casa (VPN)
- [x ] ★ Depois: por enquanto, só na rede local
- [ ?] Já no começo: Tailscale. eu tenho proton se der (SSH, Samba e adb de qualquer lugar)
- [ ] Nunca

---

## Parte 3: Kotlin e Android Studio

### 3.1 Os cinco `.java` atuais
- [ ] ★ Ficam em Java; código novo em Kotlin
- [ ] Converter aos poucos, quando mexer em cada um
- [ x] Converter todos de uma vez

### 3.2 O build do celular (Termux, `buildApk.py`) depois do PC
Você disse que o ambiente atual vai rodar principalmente no emulador (fase C).
- [ x] ★ Continua mantido, para o celular e para a fase C
- [ ] Congelado: funciona enquanto der, sem acompanhar versões
- [ ] Aposentado depois que o PC estiver estável

---

## Parte 4: ordem das próximas fases

Numere de 1 em diante (B pode ser só o spike primeiro):

- [ ] **B**: versão Linux do app (começa pelo spike Qt Multimedia × mpv com NVDEC e Vulkan)
- [ ] **C**: o ambiente atual (Termux, Fedora e Claude Code) dentro do emulador
- [ ] **D**: o PC como servidor de vídeo para o celular
- [ ] **E**: SMB no app, como o VLC (não depende do PC, pode vir antes)
- [ ] Job `linux` na nuvem (não depende do PC, pode vir já)
essa ordem
---

## Parte 5: fases futuras (pode responder depois)

### 5.1 Fase B: motor de vídeo no PC
- [x ] ★ Decidir pelo spike (o mesmo vídeo 4K60 no Qt Multimedia e no mpv)
- [ ] Já prefiro o mpv
- [ ] Já prefiro o Qt Multimedia

### 5.2 Fase B: yt-dlp no Linux
- [x ] ★ Junto com 5.1 (o mpv traz o yt-dlp com HD; o Qt Multimedia usa o yt-dlp em Python)
- [ ] yt-dlp em Python, sempre
- [ ] mpv, sempre

### 5.3 Fase B: redução de vídeo no PC (NVENC)
- [ x] ★ Só para converter vídeos para o celular
- [ ] Não precisa no PC
- [ ] Também para outros usos (quais?):

### 5.4 Fase C: para que o ambiente atual no emulador?
- [ x] Continuar usando o Claude Code do jeito de hoje (Termux + Fedora)
- [ ] Testar o build do Termux (`buildApk.py`) sem o celular
- [ ] Testar o app como ele roda no Termux:X11
- [ ] Outro:

Obs.:

### 5.5 Fase D: servidor de vídeo
- [ ] ★ Jellyfin (pronto; o app vira cliente dele)
- [ x] Servidor próprio, pequeno, integrado ao app

Onde ficam os vídeos no PC (caminho, tamanho da biblioteca):

### 5.6 Fase E: servidores SMB além do PC
- [ x] Só o PC
- [ ] Um NAS (qual?):
- [ ] Um Windows
- [ ] Outros:

### 5.7 Fase E: login no SMB
- [ x] ★ Usuário e senha (guardados no Android Keystore)
- [ ] Convidado, sem senha (só na rede local)

### 5.8 Fase E: a libsmb2 tem CVEs abertos (2026-10-14)
- [ x] ★ Usar só depois de sair uma correção (ou com o patch aplicado)
- [ ] Usar a 6.2 assim mesmo, só contra o meu PC

---

## Algo que eu não perguntei?

o app vai ter um port pra windows

o app vai suportar surrund virtual no linux e dolby atmos

vai ter opção de vulkan decoder e vaapi. no windows lav decoder.