# A casca do app, numa página

A interface do OwlView sozinha, no navegador, sem nada por trás (o usuário, 2026-12-24: "fazer só a casca do app, só a interface sem função, para ficar mais fácil visualizar o resultado da interface antes de ter que compilar o app inteiro"). É o QML do app de verdade, não uma imitação: roda no Qt para WebAssembly, compilado pelo `emcc`. Os arquivos, as playlists e os downloads que aparecem são inventados.

**O celular não compila nada.** O motor (o `owlview.wasm`) vem pronto da nuvem, e o QML é lido da pasta a cada abertura da página: mudou um `.qml`, recarregue.

## Ver as suas mudanças no celular

No container, a partir da raiz do repositório:

```sh
# Uma vez, e de novo quando o C++ mudar: o motor pronto, da última execução verde
gh run download -R JoaoRoch4/OwlView -n owlview-web -D build/web/site \
  "$(gh run list -R JoaoRoch4/OwlView -w Web -s success -L 1 --json databaseId -q '.[0].databaseId')"

node web/ts/serve.mts        # e abra http://127.0.0.1:8790 no Firefox
```

Um `.qml`, um ícone, uma tradução ou um dado inventado (`web/ts/app/`) mudado aparece ao recarregar a página. Só uma mudança no C++ que desenha, ou numa propriedade nova que o QML usa, pede um motor novo: faça o push e espere o workflow **Web**.

## Como funciona

| Parte | Onde |
|---|---|
| O QML, os ícones e os textos do app | os da pasta, empacotados num recurso do Qt a cada carga (`ts/bundle.mts`, `ts/rcc.mts`) |
| O C++ que desenha e mede (temas, ícones, luz, listas) | o do app, compilado como está (a lista `real` do `CMakeLists.txt`) |
| O resto do C++ (player, listas, downloads, Android) | dublês, feitos dos cabeçalhos do app por `tools/make_doubles.py` a cada configure |
| O que os dublês respondem | TypeScript, em `ts/app/`: `files.mts` (os arquivos), `home.mts`, `lists.mts`, `player.mts`, `kinds.mts` |
| O Qt Multimedia, que não existe no WebAssembly | `src/mediaplayer.{h,cpp}`: o relógio anda, e o vídeo é uma imagem parada |
| O cubo da demo | `src/webgpu/`: o Dawn no lugar do OpenGL ES 3.2 (abaixo) |
| As miniaturas | `src/pictures.cpp` desenha uma paisagem a partir do nome do arquivo |

**Um dublê** tem o nome, as propriedades, as funções, os sinais e os enums da classe do app, lidos pelo `moc`: uma propriedade nova aparece sozinha. Sem resposta no TypeScript, ela vale vazio ou zero. Para dar uma, no `ts/app/`:

```ts
PlayerSession: {
  first: () => ({ loopMode: 0 }),            // os valores ao nascer
  calls: { next: (self) => go(self, 1) },    // o que uma função faz ou devolve
  wrote: { shuffle: (self, on) => { … } },   // o QML mudou uma propriedade
},
```

Uma propriedade que falta no TypeScript é avisada no console ("has no property").

**Uma thread só:** a página não tem outras, então o `Worker` e a thread do log da owl-stl são trocados por versões que fazem tudo na hora (`src/onethread/`).

**Só números na ponte** (`src/double.cpp`): o `embind` sem `eval` guarda os textos de todas as chamadas numa lista só, e uma chamada dentro de outra os libera duas vezes. O C++ busca o texto no lugar disso.

## O cubo, pelo Dawn

A demo do cubo do app (`src/presentation/demo`) também está na página, desenhada pelo **Dawn**, a implementação de WebGPU do Google (o usuário, 2026-12-25: "instala o google dawn na demo", "o cubo na página desenhado pelo Dawn"). Informações técnicas → segure a linha **WebGPU**.

- O `emcc` traz a API em C++ do Dawn pronta (`--use-port=emdawnwebgpu`, a versão que vem com ele); quem desenha é o Dawn que já está dentro do navegador. O Chrome do Android tem; um navegador sem WebGPU mostra um aviso, e nada é baixado.
- O Qt Quick não desenha com WebGPU: ele fica no WebGL. O cubo é desenhado num canvas que ninguém vê e copiado para uma textura do Qt, no mesmo instante (`src/webgpu/cubepicture.cpp`).
- O mundo (`cubeworld`) e a luz (`environment`) são os do app, compilados como estão, e o `CubeWindow.qml` também. Só o `cubeview.cpp` é da página, com o cabeçalho do app.
- `src/webgpu/cube.wgsl` são os shaders do app, na linguagem do WebGPU. **Mudou um `.gles` lá, muda aqui.** Ele é lido a cada carga, como o QML: mudou, recarregue.
- As fotos e os HDRIs vêm num arquivo à parte (`demo.rcc`, 3 MB), só quando o cubo abre.

O desenho, e por que assim: `docs/superpowers/specs/2026-12-25-cubo-dawn-na-pagina-design.md`.

## Compilar e conferir

Num computador ou na nuvem, nunca no celular: `web/build.sh` (o cabeçalho dele diz o que precisa) deixa a página em `build/web/site`. O workflow **Web** faz isso em todo push que mexe na interface, guarda a página no artifact `owlview-web` e uma foto de cada tela no `web-shots`.

`node web/ts/check.mts` abre cada tela num Chrome sem janela, toca nela e fotografa; um erro do QML deixa a execução vermelha. `npm run check` e `npm test`, em `web/ts`, conferem o TypeScript.

## O que ela não mostra

O desempenho do celular, o som, o vídeo de verdade, as permissões e o que é do Android. Para isso, só o APK.
