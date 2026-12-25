---
name: android-37
description: Documentação do Android 37 (Android 17, com a 37.1 e a 37.2) e de todas as permissões do Android, lida página a página por um script. Use sempre que uma resposta ou um código depender de como o Android funciona - uma permissão (qual é, como se concede, desde quando existe), uma classe ou função da API (Notification, MediaCodec, ServiceInfo…), foreground service, notificação, bolha ou atualização ao vivo (Live Update), o que muda ao subir o targetSdk ou o compileSdk para 37, um comportamento que mudou no Android 17 (rede local, áudio em segundo plano, limite de memória, System.load), a diferença entre 37, 37.1 e 37.2 - mesmo que o usuário não cite a documentação nem o número da API. Não é para Gradle, assinatura de APK nem as regras de JNI de um projeto.
---

# Android 37

O Android 37 (Android 17, "Cinnamon Bun") mudou permissões, áudio, memória e notificações,
e ainda ganhou duas versões menores no mesmo ano. **O que se lembra de cor costuma ser de
uma versão anterior.** Por isso: leia a página antes de afirmar, e diga qual página leu.

## Ler a documentação

O script fica em `scripts/android37.py`, na pasta desta skill (Python 3.12, sem nada a
instalar; `python3` na frente, porque o zip da skill perde a permissão de executar). As páginas estão em inglês; responda na língua do usuário.

```sh
A=<pasta desta skill>/scripts/android37.py
python3 $A perm POST_NOTIFICATIONS ACCESS_LOCAL_NETWORK   # permissões, pelo nome (aceita um pedaço)
python3 $A page Notification.Builder                      # uma classe: se for longa, só os títulos
python3 $A page Notification.Builder -s setShortCriticalText   # só uma função ou um trecho
python3 $A page develop/ui/views/notifications/live-update     # um guia, pelo endereço
python3 $A search 'while-in-use' -d develop               # procurar uma expressão (pede a cópia)
```

- **De onde vem:** de uma cópia nesta máquina, senão do developer.android.com, que serve
  cada página em Markdown (guardada em cache). `where` diz qual das duas está valendo.
- **`search` só funciona com a cópia** (290 MB): `python3 $A fetch` a baixa do repositório privado
  `JoaoRoch4/claude-storage`, pelo `gh`. Pergunte antes num celular com pouco espaço.
- **A cópia é de 2026-12-25.** Para algo mais novo, ou se o que ela diz não bate com o
  aparelho, compare com a página do site.
- Leia por trecho (`-s`): a página de uma classe grande tem mais de 60 mil caracteres.

## Por onde começar

| A pergunta | Leia |
|---|---|
| Uma permissão pelo nome | `python3 $A perm NOME` |
| Quais permissões existem para uma tarefa | [references/permissions.md](references/permissions.md): as 370, por jeito de conceder |
| Subir o `targetSdk` para 37, ou algo que quebrou no Android 17 | [references/android-17.md](references/android-17.md) |
| Como pedir uma permissão | `training/permissions/requesting`, `…/requesting-special` |
| Foreground service: tipos, limites, início em segundo plano | `develop/background-work/services/fgs/service-types`, `…/timeout`, `…/restrictions-bg-start` |
| Notificação, atualização ao vivo, bolha | a seção abaixo |
| O que é novo numa classe | `python3 $A page CLASSE` e `sdk/api_diff/37/changes/<pacote.Classe>` |
| Todas as mudanças de uma versão | `sdk/api_diff/37/changes/changes-summary` (também `37.1` e `37.2`) |

## Permissões: o jeito de conceder decide o código

O script diz o tipo. Cada um pede um código diferente, e confundi-los é o erro mais comum:

- **runtime** (`dangerous`): declarar no manifesto **e** pedir pelo diálogo do sistema, na
  hora da ação. Confira a cada uso, porque o usuário pode tirá-la.
- **normal:** basta declarar. Se o nível traz `appop`, ainda pode ser desligada: confira com
  a função própria (`canPostPromotedNotifications()`, por exemplo).
- **acesso especial** (`appop`): declarar e abrir a tela das Configurações; não há diálogo.
  Confira de novo no `onResume()`.
- **do sistema** (`signature`, `role`, `internal`): um app comum não recebe.

**A página nem sempre traz o nível inteiro.** `REQUEST_INSTALL_PACKAGES` aparece só como
`signature`, mas o usuário a concede em Configurações (`canRequestPackageInstalls()`), e
`DUMP` não traz nível nenhum. Se o nível contradiz o que o texto da permissão manda fazer,
leia também a classe que a usa e diga ao usuário que a página é incompleta.

## 37, 37.1 e 37.2

`SDK_INT` é 37 nas três. O que entrou na 37.1 ou na 37.2 ("Added in version 37.2") só se
distingue por `Build.VERSION.SDK_INT_FULL`:

```kotlin
// SDK_INT can't tell 37 from 37.2; SDK_INT_FULL can (API 36 and later).
if (Build.VERSION.SDK_INT >= 36 &&
    Build.VERSION.SDK_INT_FULL >= Build.VERSION_CODES_FULL.CINNAMON_BUN_2) { … }
```

Antes de usar algo da 37.1 ou da 37.2, confira o `compileSdk` do projeto e a versão do
aparelho (`adb shell getprop ro.build.version.sdk_full`).

## Atualização ao vivo e bolha são duas coisas

Quem usa o celular chama as duas de "bolha". Descubra de qual se fala antes de responder:

- **Atualização ao vivo** (Live Update): a notificação de algo em andamento, com um chip na
  barra de status. Precisa de `POST_PROMOTED_NOTIFICATIONS` (normal), `setOngoing(true)`,
  `setRequestPromotedOngoing(true)` e um título; não pode ter `RemoteViews`, ser resumo de
  grupo, colorida nem de canal `IMPORTANCE_MIN`. O texto do chip (`setShortCriticalText`)
  só aparece inteiro com menos de 7 caracteres; o resto vai no texto da notificação.
  `develop/ui/views/notifications/live-update`, e `…/metric-style` (novo na 37).
- **Bolha** (bubble): uma janela que flutua sobre os outros apps. A de notificação é para
  conversas (`develop/ui/compose/notifications/bubbles`). No Android 17 o usuário pode pôr
  **qualquer app** numa bolha, segurando o ícone dele: a janela muda de tamanho, então o app
  precisa aguentar isso.

O fabricante pode exigir mais para promover uma notificação, e a documentação não diz
quantos chips aparecem juntos: isso se confere no aparelho.

## Ao responder

- Diga a página de onde veio (o script imprime o endereço na primeira linha).
- Separe o que vale para **todo app** no Android 17 do que só vale com `targetSdk 37`.
- O que a documentação não diz, diga que não diz. Não complete de memória.
- As regras do projeto vêm antes. No OwlView, permissão, serviço e JNI seguem a skill
  `android-kotlin-jni`: esta aqui diz o que o Android faz, aquela, onde e como escrever.

## Manutenção

`references/permissions.md` é gerado: `python3 $A permissions-list > references/permissions.md`. O
`references/android-17.md` é um resumo escrito à mão das páginas que ele cita. Numa cópia nova,
troque o `PACK` do script e refaça os dois.
