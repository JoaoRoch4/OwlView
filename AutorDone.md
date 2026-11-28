# AutorDone

O que já foi concluído do `AutorTodo.md`, recortado de lá ao terminar (marcado `[✓]`, com a data e uma nota do que foi feito). Cada item fica na seção em que estava.

## Tarefas

- [✓] Primeira tarefa: Cheque se o qt suporta um svg colorido caso não suporte use o vcpkg para instalar uma que suporte.
  *(2026-11-20: suporta, nada a instalar pelo vcpkg.)* O Qt SVG (`Qt6::Svg`, já linkado) renderiza o perfil SVG Tiny 1.2 estático, cores, gradientes e opacidade inclusos, e desde o Qt 6.7 também `mask`, `pattern`, `marker` e filtros (`feGaussianBlur`, `feOffset`, `feFlood`, `feComposite`, `feMerge`, `feColorMatrix`), o que basta para desenhar uma sombra dentro do próprio SVG. Não suporta `clipPath` nem `feDropShadow`. Conferido renderizando com o `QSvgRenderer` um SVG com gradiente, três cores, opacidade e uma sombra por filtro, e os três SVGs de referência do `AutorTodo.md`, todos válidos e sem avisos. O app já usa SVGs coloridos (o `Play_Icon.svg` é um círculo `#9E9E9E` com o triângulo branco). As cores só se perdem quando o QML tinge o ícone: o `Icon.qml` com `tint` (um `MultiEffect` com `colorization`) ou o `icon.color` de um `Button` do Material; o `Icon.qml` sem `tint` e o `CustomButton` desenham as cores do arquivo.

## Bugs

- [✓] Sombra da barra da home: Corrigir sombra errada na esquerda ao puxar (a barra mini parece correta).
  *(2026-11-28: o usuário não a viu mais: "2 não vi mais".)* Nenhuma mudança feita para ela; se voltar, entra de novo no `AutorTodo.md`.

- [✓] !! quando clicado em uma aba nas gavetas o cursor te leva para o ultimo item !!
  *(2026-11-20: `2d59891`, `a3997f0`; teste `f3025d3`; marcado como feito pelo usuário em 2026-11-22.)* A lista da aba nova herdava a rolagem da aba anterior, limitada ao fim quando era mais curta, e o `topScrolled` gravava esse fim como o lugar da aba (o `viewTop` da playlist, o `keepTop` da pasta) antes de o `place()`/`placeTop()` lê-lo. Agora o lugar só é guardado quando um item ou arquivo é aberto dali (`keepPlace()`); sem lugar guardado, a lista abre no topo (a gaveta da playlist ainda vai ao item que toca se ele mudou com ela fechada). Teste: `tst_ui_drawer` (uma playlist de 42 itens rolada e fechada volta ao topo; rolada, com um item tocado e fechada, volta onde estava).

- [✓] !!! Cabeçalho em cima some e nao volta mais nem com gesto de descer. Cabeçalhos da janela home tipo "para voce" tambem nao respeitam nenhom gesto !!!
  *(2026-11-20: conferido pelo usuário no celular na Home; `ebea5db`.)* O cabeçalho só voltava com um puxão além do topo da lista (`verticalOvershoot < -24`), e um puxão rápido podia nem mover a lista (outro handler pegava o gesto; visto no Xvfb local com o build do Termux). Agora as listas dizem onde estão ao rolar (`scrolled(y)`), e o `IdleHide.follow()` acompanha a direção: subir 32 px desde a última virada traz o cabeçalho e o prende; descer de novo, longe do topo, o solta um segundo depois do dedo. O puxão no topo continua valendo. As gavetas (`FileBrowserPanel`, `PlaylistInfo`) usam a mesma regra desde o commit seguinte. Teste: `tst_ui_idlehide`.
- [✓] Debug APK sem Unity novo.
  *(2026-11-20: os depuráveis já compilam em blocos unity; nada a mudar no build deles.)* Desde o `725d108` (2026-11-20 01:19) o `.debug` e o `.relDbg` compilam em blocos como o app: 27 blocos e nenhum fonte de `src/` sozinho, no celular (`build-debug/`, `build-relwithdebinfo/`) e na nuvem (runs `44690301232` e `44690338420`); o último build sem blocos foi o de debug de 2026-11-19 21:58, anterior a eles. No `./buildApk.py -Aw` das 06:11 os dois não mostraram nenhuma linha `Unity/` só porque estavam em dia (8,5 s e 7,2 s, nada a compilar), enquanto o `build/` recompilou tudo por um configure novo. A causa desse configure: cada pasta de build tinha sido configurada por um caminho diferente para o projeto (`~/projects`, `~/fedora/projects` e o caminho do rootfs, todos symlinks para a mesma pasta), e partir de outro caminho refaz o configure e muda todo comando de compilação. Corrigido no `buildApk.py`, que passa a resolver a raiz do projeto para o caminho real antes do CMake.

- [✓] voltar do android apenas anula a açao atual e nao fecha o a direto no na pagina home
  *(2026-11-23: `7d6c63f`, `42872e8`, `1070ebe`; ainda não conferido no celular.)* Desde o Qt 6.12, um Voltar que nenhum item aceita manda o app para segundo plano, e o `onClosing` que o `Main.qml` esperava nunca vinha: o Voltar sempre saía. A raiz do `UiMain` agora é um `BackScope`, que guarda o foco e aceita o Voltar enquanto há para onde voltar. O `BackStack` (C++) guarda os lugares desde a Home (a tela por baixo, Home numa aba ou o player, e o painel por cima, gaveta, configurações ou info, com a aba dele), e o Voltar reabre o anterior. Na Home, o Voltar fecha antes a busca, a pasta ou o trilho; com nada aberto, ela é a raiz e o app sai. Os popups pegam o foco, então o Qt os fecha antes.
- [✓] Barra inteira: Aumentar o tempo para 2s.
  *(2026-11-22: `0da7509`; o Tests da nuvem estava rodando no momento da mudança para cá.)* O trilho aberto da Home se recolhe depois de 2 s em vez de 1; o mini continua com os 5 s dele.
- [✓] Gavetas e Input: As gavetas puxam a barra atrás delas; a gaveta não bloqueia o input da aba abaixo.
  *(2026-11-20: `19e37a1`; marcado como feito pelo usuário.)* A `MouseArea` das gavetas só barrava eventos de mouse, e as listas e o swipe da Home recebem toque; a Home agora fica desabilitada enquanto uma gaveta ou as configurações a cobrem (`root.overlayOpen`).
- [✓] Abas na gaveta da playlist: As abas não rolam mais horizontalmente. isso nao acontece na gaveta de arquivos
  *(marcado como feito pelo usuário.)*
- [✓] na brra lateral usar uma sombra em vez de overlay escuro
  *(2026-11-20: `707f503`.)* O véu sobre o conteúdo saiu; a sombra do trilho (`RailShade.qml`) cresce enquanto ele abre (desfoque de 18 a 32, como uma gaveta) e um toque fora o recolhe. Teste: `tst_ui_homerail`.

## Novo

- [✓] cor e duração de cada linha no script (a saída do buildApk)
  *(2026-11-20: `4a5e897`, depois da hora e duração em toda linha de `439d170`.)* Cada coluna numa cor: a hora em azul, o tempo da execução em magenta, o tempo desde a linha anterior conforme a demora (apagado, amarelo a partir de 1 s, vermelho a partir de 10 s) e o texto pelo tipo (passo em ciano, erro em vermelho, aviso em amarelo, o fim em verde). Só num terminal e nunca com `NO_COLOR`; o arquivo de log continua sem cor.

## Substituir

- [✓] abas na na janela de config
  *(2026-11-24: `3f35ed9`, `a85386f`; ainda não conferido no celular.)* As configurações abrem numa janela própria de tela cheia (`TabWindow`), com uma barra de abas no topo (`TextTabs`): Reprodução, Arquivos, Downloads, Conversões, Image Board Helper, Idioma, Aparência e Permissões, uma página por aba. O estado das abas fica em C++, na classe-mãe `Tabs` (`SettingsTabs`), que hoje também serve às abas da gaveta de arquivos (`FileTabs`), ao trilho da Home (`HomeTabs`) e às playlists (`MediaLists`). O Voltar volta à aba anterior das configurações. Testes: `tst_tabs`, `tst_ui_tabwindow`, `tst_ui_icontabs`.
- [✓] todos os emojis por texto ou svg
  *(2026-11-24: `391cdce`; ainda não conferido no celular.)* Nenhum emoji sobrou na interface: todo símbolo que o app escrevia como texto virou um ícone SVG próprio, desenhado no estilo dos ícones do app, que segue a cor do tema (preto no claro). O redesenho dos ícones com a estética Vulkanic Ashes ficou no `TODO.md`.
- [✓] o cabeçalho das gavetas fica em cima nao ocupando espaço com sombra
  *(2026-11-20: `1cefc28`.)* A linha do cabeçalho, os lugares ou as abas da playlist e a busca saíram da coluna da gaveta para uma barra de vidro por cima da lista, com a `BarShadow` embaixo, que sobe e sai logo depois do último toque (como a linha do topo da Home). A lista corre por baixo dela e o lugar guardado conta essa margem. Teste: `tst_ui_drawer`.
- [✓] sem overlay que escurece o video quando o controle aparecer. Ambos ja possuem sombra propria
  *(2026-11-20: `955c474`, `9cf5856`.)* O painel flutuante perdeu o véu e projeta uma sombra (`ControlsSurface.qml`), mais estreito, mais alto e com bordas arredondadas; a barra fixa manteve o véu, a pedido do usuário naquele dia ("deixa o véu nos controles fixos"). Teste: `tst_ui_controlssurface`.
