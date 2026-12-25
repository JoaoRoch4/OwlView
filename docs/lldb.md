# O lldb no app

O usuário, 2026-12-25: "instala lldb dentro do apk debug", "e reldeb". O `.debug` e o `.reldebug` levam o `lldb-server` do NDK dentro do APK (uns 4 MB, `lib/arm64-v8a/liblldb-server.so`), desde a 0.1.172. O release nunca leva: a pasta é só do source set `debug` do Gradle, e o Build APK confere.

## Usar

Com o app aberto, no Termux (precisa do `pkg install lldb`, e do adb conectado ou do Shizuku) ou num computador com o adb:

```sh
tools/lldb.sh                                    # o .debug, com o prompt do lldb
tools/lldb.sh -p com.rocha.owlview.reldebug      # o outro
tools/lldb.sh -b -o 'thread backtrace all'       # só estes comandos, e sai (para um agente)
tools/lldb.sh check                              # só diz a versão do servidor
```

O app fica parado enquanto o lldb o segura. Para ele andar, `continue`; Ctrl+C para de novo; `quit` solta o app, que segue de onde estava.

| Para | Comando |
|---|---|
| Parar numa função | `breakpoint set -n owl::presentation::demo::CubeView::advance` |
| Numa linha | `breakpoint set -f cubeview.cpp -l 300` |
| Ver todas as threads | `thread backtrace all` |
| Uma variável, uma conta | `frame variable nome`, `expression nome = 3` |
| Linha a linha | `next`, `step`, `finish` |

O `.debug` é `-O0`: toda variável existe. O `.reldebug` é `-O2`: algumas aparecem como `<optimized out>`. Os dois guardam os símbolos dentro do APK.

## Como funciona

- **O `lldb-server` roda como o app**, pelo `run-as` do Android, que o Shizuku (`rish`) ou o adb chamam. É a única identidade que pode segurar o processo, e só num app depurável. Nada é copiado para o celular.
- **O nome `lib*.so`** é o que faz o Android instalá-lo com permissão de execução. Mas o servidor procura a outra metade dele pelo nome `lldb-server`: o script diz onde ela está (`LLDB_DEBUGSERVER_PATH`).
- **O modo é o `platform`, não o `gdbserver`:** no `gdbserver`, sair do lldb mata o app (testado em 2026-12-25).
- **A porta** é sorteada, no `127.0.0.1`, e só fica aberta enquanto o script roda. Nesse tempo, outro app do celular que a descobrisse controlaria o app de debug.
- **Os sinais:** o ART causa `SIGSEGV` de propósito (um `null` no Kotlin). O script os deixa passar e para no `art_sigsegv_fault`, que o ART só chama quando o crash é de verdade.
- **Os fontes:** o APK da nuvem guarda o caminho do runner, e o script o troca pela pasta deste checkout. Eles precisam ser do mesmo commit do APK.

## O que falta conferir

O fluxo inteiro (prender, parar, mudar uma variável, sair) foi testado com o lldb do NDK num programa Linux e um celular falso. A nuvem confere que o servidor dentro do APK é idêntico ao do NDK, e o emulador, que ele está instalado e que o app pode executá-lo. Mais que isso o emulador não faz: o tradutor de ARM dele cai ao abrir o servidor (que no `qemu` abre), e o lldb não se prende a um app traduzido. **Prender-se ao app no celular ainda não foi testado.**
