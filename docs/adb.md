# O app e o ADB do próprio celular

O usuário, 2026-12-25: "Faz o app se conectar no ADB, porque o Shizuki não tá funcionando". Desde a 0.1.173 o app se pareia com a **Depuração por Wi-Fi** do celular em que está, como um computador faria, e pede ao shell do Android o que antes só o Shizuku respondia: os relatórios do sistema da ponte de debug (`GET /debug/system/<nome>`). O Shizuku continua valendo; o ADB vem primeiro.

## Parear (uma vez)

1. No app: **Configurações → Permissões → ADB (Depuração por Wi-Fi)**. O Android abre nas Opções do desenvolvedor, e uma notificação do OwlView fica à espera do código.
   (Com as Opções do desenvolvedor ainda escondidas, ele abre "Sobre o telefone": toque 7 vezes no número da versão e volte ao passo 1.)
2. Ligue a **Depuração por Wi-Fi**, entre nela e toque em **Parear o dispositivo com um código de pareamento**.
3. Sem sair dessa tela, puxe a barra de notificações, toque em **Digitar o código** e mande os 6 dígitos.

A notificação diz "Pareado", e a chave da linha ADB fica ligada quando você volta ao app. O código vai na notificação porque o Android fecha a tela dele assim que outro app aparece.

- **O app nunca liga a Depuração por Wi-Fi.** Com ela desligada, a ponte responde 503 e diz por quê.
- A porta muda cada vez que ela é ligada; o app a acha sozinho.
- O Android esquece um aparelho pareado que não se conecta por alguns dias: aí é parear de novo, na mesma linha.
- O OwlView aparece nos dispositivos pareados pelo nome do pacote (`com.rocha.owlview`, `.debug`, `.reldebug`). "Esquecer" ali desfaz o pareamento.

## Como funciona

| Arquivo (`android/src/com/rocha/owlview/`) | O que faz |
|---|---|
| `Spake2.kt` | SPAKE2 sobre a edwards25519, igual byte a byte ao do BoringSSL, que o `adbd` usa. O Android só tem o SPAKE2+, que é outro |
| `AdbPairing.kt` | O pareamento: TLS 1.3, o código mais um segredo da conexão viram a senha do SPAKE2, e a chave que sai dele cifra as duas chaves públicas |
| `AdbLink.kt` | A conexão: `CNXN`, `STLS`, o TLS com a chave do app, e `exec:<comando>`. Só em `127.0.0.1` |
| `AdbPorts.kt` | A porta, que o Android anuncia na rede local (mDNS, `NsdManager`). No Android 17 pede "Dispositivos por perto" |
| `AdbShell.kt` | A chave (RSA-2048 no AndroidKeyStore: não sai do hardware do celular), se está pareado, e a conexão |
| `AdbPairReceiver.kt` | A notificação que recebe o código |
| `ShellReports.kt` | Os oito comandos, só de leitura, para o ADB e para o Shizuku |
| `SystemReports.kt` | Qual dos dois responde; o que o C++ chama (`systemreports.cpp`) |

- **Nenhuma biblioteca nova:** o TLS, o AES-GCM e o segredo da conexão (`SSLSockets.exportKeyingMaterial`) são do Android; o SPAKE2 é nosso.
- **O certificado do `adbd` não é conferido**, porque ele inventa um a cada início. Quem prova que é ele é o código do pareamento. Outro app que ouvisse no `127.0.0.1` só veria os nomes dos oito comandos.
- **A lista é fixa.** Quem tem o token da ponte recebe os relatórios, nunca um shell.

## Testar

- **No emulador, contra um `adbd` de verdade:** `gh workflow run emulator.yml --ref <branch> -f adb=true` (`.github/emulator/adb.sh`). Ele faz os três passos acima pela tela, erra o código antes, lê os oito relatórios, reabre o app, e desliga e liga a Depuração por Wi-Fi. No emulador não há Shizuku, então um relatório só pode ter vindo pelo ADB.
- **A linha das Permissões:** `tst_appaccess`, `tst_ui_accesssettings`.

## Os scripts

O `tools/debug-bridge.sh` e o `tools/lldb.sh` também não dependem mais do Shizuku: usam o `adb` conectado, senão o `native --adb`, senão o `rish` (`tools/phone-shell.sh`, testado por `tests/tst_phone_shell.py`). Antes, bastava o `rish` existir para nada mais ser tentado.
