# O app num emulador

O usuário, 2026-12-22: "Roda num emulador". A sessão do Claude na nuvem não tem KVM, e um emulador só por software, com o APK arm64 traduzido dentro dele, não chega a ser usável. O `emulator.yml` roda no próprio runner do GitHub, que tem KVM. Ele fica fora do container Fedora dos outros workflows, porque o emulador precisa do KVM do runner.

- **Quando roda:** à mão, com `gh workflow run emulator.yml --ref <branch> [-f run_id=<um Build APK com variant=debug>]`; com o `run_id` em branco, ele pega o último Build APK de debug que deu certo no branch. Também roda num push de um branch `claude/` que mexa nos arquivos dele, porque um workflow novo só pode ser disparado à mão depois de chegar à `main`.
- **O emulador:** Android 16 (API 36, a do celular), x86_64, imagem Google APIs, que roda o APK arm64 por tradução. O `-f api_level=` troca a versão.
- **O que faz** (`.github/emulator/run.sh`):
  1. Instala o APK de debug (`com.rocha.owlview.debug`) com `-g` e libera o acesso a todos os arquivos.
  2. Abre o app 4 vezes, trocando um overlay do sistema durante a partida (`check_starts`, `starts.txt`): se o Android recriar a activity antes do primeiro layout, o Qt não chama o `main()` e a tela fica vazia. Uma janela que não aparece em 40 s deixa a execução vermelha.
  3. Põe o pack real (`.github/x11/media/real`) numa pasta, com fotos e vídeos alternados.
  4. Escreve o token da ponte de debug pelo `run-as` e abre o app com `--debug-bridge`. Confere também que o `lldb-server` do APK está instalado e que o app pode executá-lo (`docs/lldb.md`).
  5. Toca a primeira foto pelo comando `play` e faz swipes de verdade (`input swipe`) para o próximo e de volta, gravando a tela (`screenrecord`).
  6. Toca um vídeo, vai para a tela inicial e confere que ele foi para a janelinha (picture-in-picture, `04-small-window.png`), depois volta ao app (`05-back.png`): se não entrar ou não voltar, a execução fica vermelha.
  7. Apaga as miniaturas, manda criar o cache (`06-thumb-cache.png`), sai do app e confere que todas voltam (`cache.txt`, `services-cache.txt`): se faltar alguma em 60 s, vermelha.
- **O que mede** (`.github/emulator/flashes.py`): o brilho de cada quadro da gravação, a 30 por segundo. Por swipe, conta os quadros dos 2,5 s seguintes mais escuros que o que havia antes e que o que assentou depois: a piscada. Também desenha uma faixa com os quadros de cada swipe.
- **O resultado:** o artifact `emulator-out`, com os prints, a gravação, as faixas, o `flashes.txt`, o estado e o log da ponte e o logcat.

## A demo do OpenGL ES

O usuário, 2026-12-25: "testa … no emulador do celular também". O `.github/emulator/cube.sh` abre as informações técnicas, segura a linha que diz OpenGL ES, gira o cubo com um dedo, usa a pinça (pelo `monkey`), troca entre dia e noite e fecha com o Voltar; cada passo com um print. Fica vermelha se a demo não abre, não é desenhada ou o Voltar não a fecha. A GPU por software de sempre (`swiftshader_indirect`) só dá o OpenGL ES 3.0, e a demo pede mais: o `-f gpu=` escolhe outra.

```sh
gh workflow run emulator.yml --ref <branch> -f cube=true -f "gpu=<modo e flags>" -f run_id=<Build APK debug>
```

## O ADB do próprio celular

O usuário, 2026-12-25: "Faz o app se conectar no ADB". O `.github/emulator/adb.sh` pareia o app com a Depuração por Wi-Fi do emulador como uma pessoa faria: a linha ADB das Permissões, a tela do Android (lida e tocada pelo `ui.py`, com o `uiautomator`) e o código digitado na notificação do app. Depois pede cada relatório do sistema à ponte de debug. No emulador não há Shizuku, então eles só podem ter vindo pelo ADB. O que o app faz: `docs/adb.md`.

```sh
gh workflow run emulator.yml --ref <branch> -f adb=true [-f run_id=<Build APK debug>]
```

## A trava do borrado

O usuário, 2026-12-26: "tem como para ligar esse modo chamar o PIN ou a digital do Android?". O `.github/emulator/lock.sh` liga o `blur`, põe um PIN no emulador e desliga: o Android tem de perguntar, e o borrado tem de ficar enquanto o PIN certo não é digitado (desistir e errar não mostram nada). Sem PIN no celular, ele desliga direto.

```sh
gh workflow run emulator.yml --ref <branch> -f lock=true [-f run_id=<Build APK debug>]
```

## O perf do Kotlin

O usuário, 2026-12-23: "Faz um perf no Kotlin que a gente só fez em C++". O `perf` do `x11.yml` só vê o C++, e o app de Linux não tem Kotlin. Aqui quem mede é a própria ART (`am profile`), que grava cada método que entra e sai, com o relógio de parede e o da CPU. Parede alta com CPU baixa é espera: outro processo do Android ainda não respondeu.

```sh
gh workflow run emulator.yml --ref <branch> -f perf=true -f "run_id=<Build APK debug> [<outro, para comparar>]"
```

- **As cenas** (`.github/emulator/kotlin-perf.sh`): o app abre; sai e volta cinco vezes; toca um vídeo com os botões de mídia; abre as três gavetas. Cada uma duas vezes: amostrada a cada 1 ms (os tempos) e com toda chamada (a contagem; os tempos dela saem inflados). No fim, o yt-dlp roda uma vez, sem medir: se falta uma classe ou função que o C++ chama, a execução fica vermelha. O `ffmpeg` dele junta um vídeo e um áudio, e o app precisa continuar aberto e respondendo. O teste chama o `libffmpeg_tool.so` direto: o programa que o abre no celular (`src/android/ffmpeg/`) falha no emulador com "Argument list too long", um defeito do tradutor de ARM dele. Com o Android 16 ARM do Google num `qemu-aarch64`, os dois funcionaram (2026-12-23).
- **A release também** (2026-12-23): a ART só mede app depurável, então ela passa pelas mesmas cenas sem medição, para provar que abre e não cai. Uma chave criada na hora a assina, e o emulador vai embora com ela.
- **O relatório** (`.github/emulator/arttrace.py`, o `report.txt` do artifact, também no log do passo): toda chamada da thread do Qt para o Java, o Kotlin do app em cada outra thread e as mensagens da thread principal do Android mais longas que um quadro, cada uma com o caminho em que o tempo foi.
- **O lldb** (`.github/emulator/lldb_stacks.py`, o `stacks.txt`; o usuário, no mesmo dia: "Usa o lldb"): no fim, enquanto o app sai e volta, para o app umas 120 vezes e conta as pilhas nativas da thread principal e da do Qt. Mostra o que o tracer da ART não vê: uma trava, o coletor de lixo, a espera dentro do binder. O C++ do app, traduzido de ARM, sai só como endereço. **Ainda não funcionou na nuvem:** o lldb do NDK cai ao se prender ao app traduzido (três tentativas, 2026-12-23); o resto do teste segue sem ele.
- **O que vale para o celular:** quem espera e pelo quê. Os milissegundos são do emulador, com o C++ em debug e traduzido de ARM.
