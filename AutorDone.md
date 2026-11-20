# AutorDone

O que já foi concluído do `AutorTodo.md`, recortado de lá ao terminar (marcado `[✓]`, com a data e uma nota do que foi feito). Cada item fica na seção em que estava.

## Tarefas

- [✓] Primeira tarefa: Cheque se o qt suporta um svg colorido caso não suporte use o vcpkg para instalar uma que suporte.
  *(2026-11-20: suporta, nada a instalar pelo vcpkg.)* O Qt SVG (`Qt6::Svg`, já linkado) renderiza o perfil SVG Tiny 1.2 estático, cores, gradientes e opacidade inclusos, e desde o Qt 6.7 também `mask`, `pattern`, `marker` e filtros (`feGaussianBlur`, `feOffset`, `feFlood`, `feComposite`, `feMerge`, `feColorMatrix`), o que basta para desenhar uma sombra dentro do próprio SVG. Não suporta `clipPath` nem `feDropShadow`. Conferido renderizando com o `QSvgRenderer` um SVG com gradiente, três cores, opacidade e uma sombra por filtro, e os três SVGs de referência do `AutorTodo.md`, todos válidos e sem avisos. O app já usa SVGs coloridos (o `Play_Icon.svg` é um círculo `#9E9E9E` com o triângulo branco). As cores só se perdem quando o QML tinge o ícone: o `Icon.qml` com `tint` (um `MultiEffect` com `colorization`) ou o `icon.color` de um `Button` do Material; o `Icon.qml` sem `tint` e o `CustomButton` desenham as cores do arquivo.

## Bugs

- [✓] Debug APK sem Unity novo.
  *(2026-11-20: os depuráveis já compilam em blocos unity; nada a mudar no build deles.)* Desde o `725d108` (2026-11-20 01:19) o `.debug` e o `.relDbg` compilam em blocos como o app: 27 blocos e nenhum fonte de `src/` sozinho, no celular (`build-debug/`, `build-relwithdebinfo/`) e na nuvem (runs `44690301232` e `44690338420`); o último build sem blocos foi o de debug de 2026-11-19 21:58, anterior a eles. No `./buildApk.py -Aw` das 06:11 os dois não mostraram nenhuma linha `Unity/` só porque estavam em dia (8,5 s e 7,2 s, nada a compilar), enquanto o `build/` recompilou tudo por um configure novo. A causa desse configure: cada pasta de build tinha sido configurada por um caminho diferente para o projeto (`~/projects`, `~/fedora/projects` e o caminho do rootfs, todos symlinks para a mesma pasta), e partir de outro caminho refaz o configure e muda todo comando de compilação. Corrigido no `buildApk.py`, que passa a resolver a raiz do projeto para o caminho real antes do CMake.
