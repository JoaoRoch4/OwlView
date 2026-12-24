# Handoff: continuar em outra conta (2026-12-24)

A conta que fazia este trabalho chegou perto do limite da semana. Este arquivo basta para outra sessão do Claude seguir. Apague-o quando os Tests da `main` estiverem verdes.

## Prompt pronto

> Leia o `CLAUDE.md` e o `docs/handoff/2026-12-24-continuar-em-outra-conta.md` do OwlView e continue de lá. Comece pelos Tests da `main`.

## Onde parou

- **`main`:** 0.1.161-beta, com o PR #148. **O merge foi antes de os Tests terminarem**, a pedido do usuário ("esquece o teste, põe na main logo, se der problema outra conta resolve"). O X11, o APK de debug, o `protocol` e a revisão automática tinham passado.
- **O último maxxxl** é o da 0.1.158 (execução 51543633191). O da 0.1.161 não foi disparado.
- **owl-stl e Upper-Level-Vulkan:** o workflow Build de cada uma está na `main`, verde. Nada pendente.
- **ImageBoardHelper e maestro-build:** nada pendente do lado do código.

## O primeiro passo

1. Ver os Tests da `main` no commit do merge: `gh api "repos/JoaoRoch4/OwlView/actions/workflows/tests.yml/runs?branch=main&per_page=1" --jq '.workflow_runs[0]|.id,.status,.conclusion'`.
2. **Vermelho:** achar a causa e corrigir numa branch, subindo o `VERSION` se o app mudar, e abrir um PR. O `tests.yml` não roda em push nas branches; dispare-o (`gh api -X POST repos/JoaoRoch4/OwlView/actions/workflows/tests.yml/dispatches -f ref=<branch>`).
3. **Verde:** perguntar ao usuário se ele quer o maxxxl da 0.1.161. Antes de disparar, veja se já há um rodando na `main`: um pedido novo cancela o anterior, e o `native maestro B -gz` dele também dispara um.

## O que o PR #148 traz

- **Atalho da rolagem infinita:** o ∞ do `TopCorner.qml`, a mesma chave `Preferences.swipePages`.
- **A música não para nas gavetas nem na Home:** o áudio puro já não parava; parava a música num vídeo de imagem parada. O `StillPicture` (`src/media/playback/`) a reconhece pelo tamanho dos pacotes (`Stillness`, `src/media/formats/stillness.h`), sem decodificar. O `PlayerSession.listening` decide.
- **Refazer miniaturas relê tudo:** `TagScan::refile()` e `MediaDb::forgetFiles()` esquecem o que foi lido dos arquivos e releem durações, tamanhos, tags e pastas. Os posts baixados ficam no banco.

Rodaram e passaram fora da nuvem: `tst_stillness`, `tst_stillpicture`, `tst_softframes`, `tst_seekpreview` e `tst_tagscan`. Os de tela (`tst_ui_topcorner`, `tst_ui_thumbsettings`) só rodam na nuvem, então ainda não foram vistos com estas mudanças.

## O que só o celular prova

Está tudo no `TODO.md`, em "Testar no celular", o mais novo em cima. O que mais importa:

- YouTube em HD e um álbum do YouTube Music por link, com a capa na notificação: o YouTube recusa pedidos da nuvem, então nunca foi visto tocando.
- Uma música do YouTube com imagem parada, ao abrir as gavetas.
- A miniatura que fica no quadro em que se soltou, com o MediaCodec.
- Quanto demora o Refazer miniaturas com a galeria inteira.
- No maestro, os três acessos especiais ligados depois de instalar (já na `main`): falta rodar `native maestro self test` no celular.

## O que vem depois

O usuário pediu para seguir a lista dele, o `AutorTodo.md`, que vem antes do `TODO.md`. Ainda abertos lá:

- "Melhorar o player da thumbnail ver bugs" e "preservar o painel durante o vídeo": pergunte o que ele espera, o texto não basta.
- A árvore de classes comum às miniaturas, ao player, ao segundo plano e ao PiP: pede um desenho antes.
- "Adicionar controles na notificação de saída de som do Android".
- SFTP e SMB 3.1: usam bibliotecas que o app ainda não usa; pergunte antes.
- JDK 27: a nuvem já usa; o Termux ainda não tinha o pacote.
- O modelo próprio para áudio na janela de informações, na owl-stl (hoje usa o do vídeo).
