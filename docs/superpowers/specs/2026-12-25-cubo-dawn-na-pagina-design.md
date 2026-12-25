# O cubo na página, desenhado pelo Dawn

O usuário, 2026-12-25: "instala o google dawn na demo"; "eu quis dizer na demo de web … e não no APK"; "sim, o cubo na página desenhado pelo Dawn".

## O que é

A demo do cubo (`src/presentation/demo`, OpenGL ES 3.2 no app) aberta na página do WebAssembly (`web/`), com a GPU usada pelo Dawn, a implementação de WebGPU do Google.

## As escolhas

| Pergunta | Escolha | Por quê |
|---|---|---|
| De onde vem o Dawn | o port `emdawnwebgpu` do Emscripten | é a API em C++ do Dawn; numa página, quem executa é o Dawn do próprio Chrome. Compilar o Dawn inteiro não faria sentido: a página não alcança a GPU sem o navegador |
| Tudo em WebGPU ou só o cubo | só o cubo | o Qt 6.12 não desenha com WebGPU; o resto da interface fica no WebGL |
| Como a imagem chega ao Qt | um canvas fora da tela, copiado para uma textura GL no mesmo quadro | o navegador copia de GPU para GPU, e o item gira, corta e some como qualquer outro |
| O que é do app | o `CubeWindow.qml`, o `cubeview.h`, o mundo e a luz | um cubo só, com um lado de cada |
| O que é da página | o `cubeview.cpp`, o `cubepicture` e o `cube.wgsl` | o GLSL ES não roda no WebGPU, e uma página tem uma thread |
| Os arquivos (3 MB) | um `demo.rcc` à parte, baixado ao abrir | a página não fica mais pesada para quem só quer ver a interface |
| Sem WebGPU | o aviso da própria janela, com o texto trocado (`bundle.mts`), e nada baixado | o Firefox do Android ainda o traz desligado |
| A fila da GPU | no máximo dois quadros esperando | o WebGPU aceita quadros sem fim, e o cubo passaria a seguir o dedo com atraso (18 s, visto no Chrome desenhando pela CPU) |

## O que precisa andar junto

- Um shader do cubo mudado no app (`src/presentation/demo/shaders`) muda no `web/src/webgpu/cube.wgsl`.
- Um lugar novo, ou a exposição de um, muda nos dois `cubeview.cpp` (`kDay`, `kNight`).

## Conferido

O `web/ts/check.mts` abre o cubo de vidro e o de pedra (as telas 14 e 15) num Chrome que desenha pela CPU. À mão, no mesmo Chrome: dia e noite, fechar e abrir de novo, arrastar, a tela em 2x, um navegador sem WebGPU. Falta o celular: a velocidade na Adreno só ele mostra.
