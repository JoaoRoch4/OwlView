# Modo privacidade e a fita da ponte de debug — design

2026-12-27. Conversa com o usuário pela ponte de debug, com o reldebug aberto numa janela flutuante.

## Os pedidos, nas palavras dele

1. "faz uma ferramenta que tira print no app e já entrega para você direto"; depois, "tá melhor ainda não só o app tirar print como ele conseguir tirar uma fita de vídeo inteira logo para você visualizar", e, perguntado como (o Claude só vê imagens): "faz o app gravar a tela normal e print só que aí ele pode exportar em uma sequência de imagens e pode ser tudo dentro da mesma imagem inclusive por isso que eu falei fita como se fosse um filme fotográfico mesmo".
2. "conserta a censura do título". Perguntado se era a notificação ou um título no app: "Os dois".
3. "também não pode ter áudio nesse modo". Perguntado o que fica mudo: tudo (o vídeo, as prévias e os sons da interface).
4. "aí renomeia o slider para modo privacidade". No menu de visualização: "Privacidade".
5. "usa o lldb tambem e um mouse virtual". Perguntado qual mouse: "Mouse do Android" (o `input mouse` do shell, pelo caminho de um dedo, em vez da injeção do QTest dentro do Qt). E o lldb: "1 e 2", para depurar e também como parte da ferramenta.

## Modo privacidade (o antigo blur)

A preferência continua `Preferences::blurThumbs` e o comando continua `blur on|off`: só o que a tela diz muda de nome. Desligar continua pedindo a digital ou o PIN (`ScreenLock`).

### O nome

- A chave de Configurações → Aparência: "Privacy mode" ("Modo privacidade"), com o subtítulo dizendo também que o app fica mudo.
- O item do menu de visualização: "Privacy" ("Privacidade"); o nome longo saía cortado ali (`e47b4915`).

### A censura dos nomes

O que já passava pelo `FileNames.shown()` continua. O que escapava (achado em 2026-12-27):

- **A notificação de reprodução e a tela de bloqueio** (`PlayerSession::updateNotification`): o título era o do arquivo (o metadado, o nome na fila ou o do caminho), e a arte era a miniatura sem blur. Com o modo ligado: o título vira os emojis do nome (`emojiName`), o artista sai e a arte sai. Ligar ou desligar o modo atualiza a notificação na hora (o `notified_` compara o texto mostrado, que agora muda com o modo).
- **Os nomes de acessibilidade dos cartões** (`HomeTile`, `HomeMasonryTile`, `HomeLine`) continuam com o nome real, de propósito (`src/CLAUDE.md`): ficam fora da tela, e só o TalkBack (desligado sem `--a11y`) e as ferramentas de agente os leem. Corrigido em 2026-12-27: este item dizia que passavam pelo `FileNames.shown()`, o que o código nunca fez.
- **Os avisos e perguntas do `FileActions`** (mover, copiar, apagar, esconder, a lixeira): diziam o nome real. Agora o nome passa pelo `emojiName` com o modo ligado.

### Sem som

Com o modo ligado, nada toca som; desligado, tudo volta como estava (nada de mudo é gravado):

- o player (`UiMain`, o `AudioOutput` do `MediaPlayer`): `muted` ligado ao modo;
- as prévias das miniaturas (`SceneThumbnail`): mudas também com o `previewSound` ligado, e o chip do som mostra mudo;
- os sons da interface (`UiSounds::sounds()`): não tocam.

## A fita (o print e a gravação da janela)

**Mudou de lugar (2026-12-27):** o print, a fita, o mouse do Android e o lldb vão para a biblioteca de agente da stl, o `owl::qt-agent` (owl-stl, `docs/superpowers/specs/2026-12-27-owl-agent-design.md`; o usuário: "vai ter que fazer uma api de interacao de agente na stl"). As rotas em TypeScript do commit `10706a9d` foram desfeitas. O que segue é o desenho de antes, guardado como histórico.

### O que muda numa regra

O design da ponte (2026-11-18) dizia "nenhuma captura de tela", pela regra de nunca capturar a tela do celular enquanto o usuário pode estar nele. O pedido de 2026-12-27 muda isso **só para a janela do próprio app**: o `QQuickWindow::grabWindow()`, que lê o que o Qt Quick desenhou. Nunca o `screencap`, nunca a MediaProjection: outro app, a barra do Android e as notificações nunca entram. Com o modo privacidade ligado, a captura sai censurada, porque é a tela do app como ela está.

### As rotas

- `GET /debug/shot`: um quadro, PNG.
- `GET /debug/film?frames=N&every=MS`: N quadros (2 a 16), um a cada MS (200 a 2000) ms, montados numa imagem só, como um filme fotográfico: os quadros lado a lado em fileiras, cada um com o tempo desde o primeiro. PNG.
- Com a janela fora da tela, 409 (como a árvore e os toques). Sem a ponte, 404.
- Cada quadro sai no tamanho lógico da janela (o da árvore, em dp): um pixel da imagem é uma coordenada de `tap`.

### Como passa pelas threads

O protocolo é TypeScript e só devolve texto, então a imagem segue o caminho do `report` (`system/<nome>`): o `debug.mts` valida e devolve um marcador (`capture`), o `bridge.mts` escreve o cabeçalho `Content-Type: image/png` sem tamanho, e o transporte escreve os bytes depois dele e fecha.

- **"debug-net"** recebe o marcador e pede a captura à GUI (`AppLine::tell`, sem esperar).
- **A GUI** (`DebugBridge::capture`) tira cada quadro com o `grabWindow()` num `QTimer`, sem nunca esperar; o tempo de cada um é o do relógio.
- **"film"** (uma thread do `owl::async`, com nome) reduz os quadros, monta a fita e codifica o PNG.
- **"debug-net"** recebe os bytes, escreve e fecha. Quem desistiu antes não recebe nada.

### A ferramenta

`tools/debug-bridge.sh [-p <pacote>] shot [arquivo]` e `film [quadros] [ms] [arquivo]`: grava o PNG (por padrão em `$TMPDIR`) e imprime o caminho, que o Claude abre com o Read.

### O mouse do Android

`tools/debug-bridge.sh mouse tap <x> <y>`, `mouse drag <x1> <y1> <x2> <y2> [ms]` e `mouse scroll <x> <y> <passos>`, nas coordenadas da árvore (dp da janela), viram o `input mouse tap|swipe|scroll` do shell do Android, em pixels da tela. A conversão: o retângulo que o despachante de toques do Android usa para a janela, no `dumpsys input` (a linha `name=<hash> <pacote>/com.rocha.owlview.PlayerActivity` com canal de entrada, `frame=[l,t][r,b]`), e o tamanho lógico da raiz da árvore: `px = l + x × (r − l) / largura`, e o mesmo no y. O `dumpsys window` não serve: numa janela flutuante da OPPO (`INPUT_FEATURE_ZOOM_WINDOW`) ele dá o retângulo antes da redução. Medido em 2026-12-27 com a janela flutuando: 360 × 640 dp, `dumpsys window` `frame=[69,189][789,1469]` (720 × 1280, mais largo que a tela), `dumpsys input` `frame=[202,65][696,943]` (494 × 878, a janela a 69%). Cada uso injeta um toque no celular que o usuário está usando: só quando ele pede.

### O lldb

`shot` e `film` aceitam `--lldb`: depois da imagem, o `tools/lldb.sh -b` lê `thread list` e a pilha da thread da GUI, e grava ao lado do PNG um `.txt` com o mesmo nome. O app para enquanto o lldb o tem (alguns segundos): por isso só com o `--lldb`.

### Fica para depois

O MP4 da gravação para o usuário assistir ("gravar a tela normal"): o Qt Multimedia grava quadros com o `QVideoFrameInput` e o `QMediaRecorder`. Vai para o `TODO.md`.

## Testes

- `npm test` (`src/ts`): as rotas `shot` e `film`, os limites, o 405, o 409 e o cabeçalho sem tamanho.
- `tst_debugbridge`: a fita montada (tamanho, quadros, a ordem) e o PNG.
- `tst_ui_debugbridge`: o `shot` de uma janela de verdade sai do tamanho lógico dela.
- Os testes de tela do modo: o nome da chave e do item do menu, o mudo do player e das prévias, o nome de acessibilidade em emojis.
- `tst_uisounds` (ou o que testa o `UiSounds`): nenhum som com o modo ligado.
