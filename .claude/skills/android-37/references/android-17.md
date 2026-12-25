# O que muda no Android 17 (API 37)

Resumo de `about/versions/17/behavior-changes-all`, `…/behavior-changes-17`, `…/features` e
das páginas citadas nas linhas (cópia de 2026-12-25). Abra o trecho antes de mexer no código:
`android37.py page about/versions/17/behavior-changes-17 -s "Safer Native"`.

- [Para todo app, mesmo sem subir o targetSdk](#para-todo-app)
- [Só com targetSdk 37](#só-com-targetsdk-37)
- [O que há de novo](#o-que-há-de-novo)
- [Revisar um projeto](#revisar-um-projeto)

## Para todo app

| Mudança | O que acontece | O que fazer |
|---|---|---|
| Limite de memória por app | o sistema mata o app que passa do limite, que depende da RAM. Na 37.2, `REASON_MEMORY_LIMITER` (17); na 37 e na 37.1, `REASON_OTHER` com `MemoryLimiter:AnonSwap` na descrição | ler o `ApplicationExitInfo`; testar com `am memory-limiter manual <pid> <MB>` |
| Áudio em segundo plano | sem tela visível nem foreground service (que não seja `shortService`), tocar e mudar o volume **falham em silêncio**, e o foco de áudio volta `AUDIOFOCUS_REQUEST_FAILED` | iniciar o serviço `mediaPlayback` com o app na tela; mantê-lo numa pausa curta. `about/versions/17/changes/bg-audio` |
| Loopback entre perfis | `127.0.0.0/8` entre o perfil pessoal e o de trabalho é barrado; no mesmo perfil, nada muda | nada, se os dois apps estão no mesmo perfil |
| Teclado depois de girar | não volta sozinho quando o app não trata a mudança | `stateAlwaysVisible`, ou pedir o teclado de novo |
| Touchpad capturado | manda movimento relativo, como um mouse | `requestPointerCapture(View.POINTER_CAPTURE_MODE_ABSOLUTE)` para o antigo |
| SMS com código | atrasa 3 horas para quem não é o destinatário | SMS Retriever ou User Consent |
| Android Keystore | 200 mil chaves por app; 50 mil com `targetSdk 37` | não criar chave sem apagar |
| Bluetooth | o sistema refaz o pareamento perdido; `ACTION_KEY_MISSING` só sai se ele falhar | conferir quem escuta esse aviso |

**Avisado para depois:** no Android 18, `ACTION_SEND` e `ACTION_IMAGE_CAPTURE` deixam de dar
a permissão do URI sozinhos: ponha já o `FLAG_GRANT_READ_URI_PERMISSION` (e o de escrita na
captura). O `usesCleartextTraffic` vai sair: use o `networkSecurityConfig`.

## Só com targetSdk 37

| Mudança | O que acontece | O que fazer |
|---|---|---|
| Rede local | falar com `10/8`, `172.16/12`, `192.168/16`, `169.254/16`, `100.64/10`, multicast ou um nome `.local` pede `ACCESS_LOCAL_NETWORK` (runtime, grupo de dispositivos próximos). Vale para qualquer biblioteca, nativa também. O `127.0.0.1` não está na lista | pedir a permissão, ou usar um seletor do sistema (`NsdManager` com `FLAG_SHOW_PICKER`). `privacy-and-security/local-network-permission` |
| `System.load()` | um `.so` que não esteja só para leitura dá `UnsatisfiedLinkError` | `File.setReadOnly()` antes de carregar |
| `static final` | mudar por reflexão dá `IllegalAccessException`; por JNI (`SetStatic…Field`) **derruba o app** | não mudar |
| `MessageQueue` | implementação nova, sem trava | não usar reflexão nos campos privados. `about/versions/17/changes/messagequeue` |
| Áudio em segundo plano | o serviço precisa ainda da capacidade while-in-use: iniciado com o app na tela, ou por uma ação do usuário | não começar a tocar a partir do `BOOT_COMPLETED` |
| Telas a partir de 600 dp | acabou a saída que mantinha orientação, tamanho e proporção fixos | layout que se adapta. `about/versions/17/changes/ff-restrictions-ignored` |
| Certificate Transparency | ligada por padrão nas conexões TLS | testar servidores com certificado próprio |
| ECH | usado no TLS quando a biblioteca e o servidor sabem | `<domainEncryption>` para mudar por domínio |
| Abrir tela do segundo plano | o endurecimento chega ao `IntentSender` | trocar `MODE_BACKGROUND_ACTIVITY_START_ALLOWED` por `…_ALLOW_IF_VISIBLE` |
| Widgets | `RemoteViews` acima de `6 × largura × altura` bytes lança exceção | reduzir as imagens |
| `setContentCaptureEnabled(false)` | não desliga mais a captura | `FLAG_SECURE` |
| Bluetooth RFCOMM | `read()` devolve `-1` no fim, em vez de só lançar | conferir o `-1` no laço |
| Contatos | colunas de conta fora do `Data`; consulta estrita sem `READ_CONTACTS` | ler do `RawContacts`, ou usar o Contact Picker |
| Senha com teclado físico | nenhuma letra aparece | nada |
| SMS comum com código | também atrasa 3 horas | SMS Retriever ou User Consent |

## O que há de novo

- **Notificação:** o `MetricStyle`, com até 3 medidas
  (`develop/ui/views/notifications/metric-style`), e as cores com significado
  (`createSemanticStyleAnnotation`: info, safe, caution, danger).
- **Bolhas:** qualquer app pode virar uma, pelo usuário (`about/versions/17/release-notes`).
- **Diagnóstico:** os gatilhos do `ProfilingManager` (`TRIGGER_TYPE_COLD_START`, `…_OOM`,
  `…_ANOMALY`, `…_KILL_EXCESSIVE_CPU_USAGE`) e o `getPendingJobReasonStats()`.
- **Alarme sem wake lock:** `setExactAndAllowWhileIdle` com um `OnAlarmListener`.
- **Handoff:** continuar a tela em outro aparelho (`setHandoffEnabled`).
- **Contact Picker**, modo de proteção avançada (`AdvancedProtectionManager`) e assinatura
  de APK híbrida, com chave pós-quântica.

## Revisar um projeto

Uma busca por linha da tabela diz se ela se aplica. Num app com código nativo, comece por:

```sh
git grep -nE 'System\.load\(|dlopen'                     # o .so é só para leitura?
git grep -nE 'SetStatic[A-Za-z]+Field|setAccessible\('   # muda um static final?
git grep -nE 'MulticastSocket|NsdManager|SSDP|192\.168'  # rede local?
git grep -nE 'foregroundServiceType|startForeground'     # começa com o app na tela?
git grep -nE 'ACTION_SEND|ACTION_IMAGE_CAPTURE'          # dá a permissão do URI?
git grep -nE 'usesCleartextTraffic|BACKGROUND_ACTIVITY_START_ALLOWED'
```

A busca não pega o que vem de fora: um app que abre links do usuário (um player, um
navegador) também cai na rede local quando o link é `http://192.168…`.

Diga, de cada linha, se ela se aplica e onde (`arquivo:linha`), e o que só o aparelho prova.
