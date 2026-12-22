# O app num emulador

O usuário, 2026-12-22: "Roda num emulador". A sessão do Claude na nuvem não tem KVM, e um emulador só por software, com o APK arm64 traduzido dentro dele, não chega a ser usável. O `emulator.yml` roda no próprio runner do GitHub, que tem KVM. Ele fica fora do container Fedora dos outros workflows, porque o emulador precisa do KVM do runner.

- **Quando roda:** à mão, com `gh workflow run emulator.yml --ref <branch> [-f run_id=<um Build APK com variant=debug>]`; com o `run_id` em branco, ele pega o último Build APK de debug que deu certo no branch. Também roda num push de um branch `claude/` que mexa nos arquivos dele, porque um workflow novo só pode ser disparado à mão depois de chegar à `main`.
- **O emulador:** Android 16 (API 36, a do celular), x86_64, imagem Google APIs, que roda o APK arm64 por tradução. O `-f api_level=` troca a versão.
- **O que faz** (`.github/emulator/run.sh`):
  1. Instala o APK de debug (`com.rocha.owlview.debug`) com `-g` e libera o acesso a todos os arquivos.
  2. Põe o pack real (`.github/x11/media/real`) numa pasta, com fotos e vídeos alternados.
  3. Escreve o token da ponte de debug pelo `run-as` e abre o app com `--debug-bridge`.
  4. Toca a primeira foto pelo comando `play` e faz swipes de verdade (`input swipe`) para o próximo e de volta, gravando a tela (`screenrecord`).
- **O que mede** (`.github/emulator/flashes.py`): o brilho de cada quadro da gravação, a 30 por segundo. Por swipe, conta os quadros dos 2,5 s seguintes mais escuros que o que havia antes e que o que assentou depois: a piscada. Também desenha uma faixa com os quadros de cada swipe.
- **O resultado:** o artifact `emulator-out`, com os prints, a gravação, as faixas, o `flashes.txt`, o estado e o log da ponte e o logcat.
