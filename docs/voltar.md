# O Voltar do Android

Como o Voltar (e o X do player) funciona no OwlView. Saiu do `CLAUDE.md` em 2026-12-16, para ele caber no limite.

## O Qt 6.12 e o Back

Um `Key_Back` que nenhum item aceita manda o app para segundo plano (`moveTaskToBack`, no `keyUp` do plugin Android do Qt), e o `closing` da janela nunca vem. O Back chega pelas teclas, só ao item com foco e aos pais dele:

- a raiz do `UiMain` é um `BackScope` (`qml/ui/app/BackScope.qml`), que guarda o foco e aceita o Back enquanto `canGoBack`;
- todo popup tem `focus: true`, para o Qt fechá-lo com o Back antes.

Até 2026-11-23 o `Main.qml` esperava o `onClosing`, e o Voltar sempre saía do app.

## O registrador de passos (`BackStack`)

O que o Back faz é o `BackStack` (`src/presentation/ui/backstack.{h,cpp}`).

O `UiMain` informa cada lugar a que chega (`notePlace()` → `reach()`), e cada lugar é um `BackPlace`:

- a tela de baixo: a Home ou o player;
- na Home, a aba, a pasta aberta em Pastas (a URL), a busca com o texto e onde a lista estava rolada;
- o painel por cima (gaveta da playlist, arquivos, configurações) e a aba dele.

O Back reabre o lugar anterior (`back()` → `UiMain.restore()`): a gaveta na aba dela, o player, ou a Home na aba, na pasta ou na busca, rolada onde estava (`HomeScreen.reopen()`).

**A raiz** é o Para você sem nada aberto. Chegar lá zera a pilha, e o Back nela deixa o app ir para segundo plano. O trilho aberto fecha antes.

Pedidos do usuário:

- 2026-11-23: "refaz a ação anterior tipo reabre uma gaveta…, se estiver já na home sai do app";
- 2026-12-16: "se você clicar na mídia e depois voltar, ele volta para os arquivos… Eu queria voltar no mosaico naquela foto ainda, na posição daquela foto", "de resto ele tem que voltar para onde ele estava", "com o X voltando também".

Regras da pilha:

- **Mesma tela:** chegar a um lugar que já está na pilha volta até ele, em vez de empilhar de novo. Fechar uma gaveta à mão, ou tocar um vídeo de uma gaveta sobre o player, nunca faz o Back reabrir o que acabou de sair, e a pilha não entra em laço.
- **Uma atualização, não um passo:** outra aba da mesma gaveta, ou o texto da busca mudando, só atualiza o topo.
- **Passos:** outra aba da Home e cada pasta são passos.
- **Limite:** `kMaxPlaces` (32); os passos mais velhos saem primeiro.

**O X do player** (`closeVideo`) usa o `leavePlayer()`: volta ao último lugar antes do player, de onde o vídeo veio. Até 2026-12-16 ele sempre mostrava a aba Pastas.

## Os sons

O usuário, 2026-12-23: "cria a libsounds.a e toca ao avançar na navegação", "Usa o libopus no vcpkg".

- **Quando:** o `BackStack` emite `advanced()` quando empilha um lugar novo depois de outro. O lugar em que o app abre e outra aba do mesmo painel não contam. **Voltar** ("Esse pra voltar") é o `wentBack()`: o gesto, o X do player, uma gaveta fechada à mão, qualquer lugar que já estava na pilha; sair do app fica mudo. O `UiMain` repassa ao `UiSounds.play()`, que respeita `Preferences::uiSounds` (Configurações → Aparência).
- **As outras situações** ("cria várias pastas para várias situações para colocar um som"): cada uma é uma pasta de `src/presentation/sounds/`, com a tabela no `README.md` de lá, e o `UiSounds.play(…)` a toca de onde ela acontece. Uma pasta vazia fica muda.
- **O clique e o menu** esperam 40 ms, porque nenhum botão diz o que o toque dele faz: se nesse tempo tocar algo mais certo (um passo, uma chave, um erro), só ele toca. O `UiSounds.watch(janela)` se liga ao `clicked` dos botões (`AbstractButton`) debaixo de cada toque, e o menu é o `Modals` que abre.
- **A `libsounds.a`** (`src/presentation/sounds/`, com o próprio `CMakeLists.txt`, usado pelo app e por `tests/`): os `.opus` das pastas embutidos, lidos pelo `decodeOpusFile` (as páginas Ogg aqui, os pacotes no libopus do vcpkg) e tocados por um `QSoundEffect` cada, que descansa sem som e não pede o foco de áudio.
- **O volume** ("Equaliza os soms pelo app"): ao decodificar um som, o app o leva ao mesmo volume dos outros (`loudness.h`: −20 dB nos 50 ms mais altos, com o pico até −1 dB, para nada distorcer), sem ajuste em cada arquivo. O clique dura 4 ms e chega no limite do pico, uns 2 dB abaixo dos outros.
- **A intensidade** ("faz a intensidade do app ser a mesma do android", "Sem barra proprio"): vídeos e sons tocam sem volume próprio, no volume de mídia do Android (as teclas do celular). As barras de volume do player saíram.
- **A thread dos sons** ("Coloca os soms na própria thread"): a `sounds`, do `Sounds`, nasce no primeiro som e morre com o app. Ler, decodificar, nivelar e abrir a saída de áudio do celular é tudo nela; a tela só entrega o pedido.
- **Um som novo:** o áudio na pasta da situação. O `maestro B` faz o `.opus` (o passo `sounds`; à mão, `maestro sounds`), e o CMake põe na `libsounds.a` todo `.opus` das pastas. O original fica só no aparelho (o `.gitignore`); o `.opus` vai no commit, que é de onde a nuvem compila.

## A rolagem

- **Guardar:** cada lista da Home emite `scrolled(y)` (`contentY - originY`). A `HomeScreen` guarda isso em `scrollY`, e o `UiMain` passa ao `BackStack.keepScroll()`, que só atualiza o topo quando ele é aquela lista: mesma aba, pasta e busca.
- **A lista some com o player:** o `Loader` da Home fica inativo enquanto o player aparece, e a lista é refeita do zero quando a Home volta.
- **Devolver:** o `reopen()` segura o `scrollY` no valor guardado e o entrega à lista nova pelo `scrollTo(y)` dela. Quem faz isso é o `ScrollGoal` (`qml/ui/widgets/ScrollGoal.qml`), que move a lista até lá e, numa lista paginada, espera as páginas seguintes até chegar. Um dedo na lista cancela.

## Testes

- `tests/tst_backstack.cpp`: a pilha.
- `tests/tst_sounds.cpp`: o arquivo Opus da `libsounds.a` decodificado, e os recusados.
- `tests/tst_ui_homesteps.cpp`: pela tela. Rola uma pasta no mosaico, toca uma foto e confere que o Back e o X voltam à pasta na mesma posição, depois às Pastas, ao Para você, e que o app então vai.
- `tests/tst_ui_homeback.cpp`: a seta da própria Home (`HomeScreen.back()`).
