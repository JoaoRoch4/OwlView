# As estatísticas do vídeo, ao vivo

## Pedido

- "Baixa o CPU-ID pelo vcpackage e também usa o GLEs para criar um modal na janela de vídeo em que ele mostra todos os status do celular e também do vídeo em si, quantos frames ele está rodando, quantos frames foram perdidos e tal, igual as estatísticas para nerd do YouTube, só que também com informações do celular." (o usuário, 2026-12-24)
- "Lembrando que esse modal tem que rodar na thread dos modais, tá? Senão trava a interface principal." (no mesmo dia)

## O que é

Um painel sobre o vídeo, com números que mudam a cada segundo. O vídeo continua tocando, e um toque fora dele chega ao player, como no YouTube: por isso ele não é um `DrawModal`, que pararia tudo o que está atrás. Ele abre pela linha "Estatísticas" do menu do vídeo pausado (segurar), que também o fecha, e fecha no ✕.

| Linha | De onde vem |
|---|---|
| Vídeo: tamanho, quadros por segundo, codec | os metadados do `QMediaPlayer` |
| Decodificador | o `MediaInfo` (a mesma frase da janela de info) |
| Quadros: os que chegam à tela por segundo, os perdidos e o total | `FrameStats` |
| Tela: a taxa, e quantas atualizações cada quadro dura | `QScreen` e `framepacing` |
| Processador: o nome dos núcleos, e a velocidade deles agora | `cpuid` e o `cpufreq` do kernel |
| App: quanto da CPU ele usa, e a memória | `CLOCK_PROCESS_CPUTIME_ID` e `/proc/self/statm` |
| GPU: o nome, e o tempo de cada quadro nela | o GL (`GpuTimer`) |
| Memória do celular | `/proc/meminfo` |
| Bateria: carga, temperatura, e se o Android está segurando o celular por calor | `PowerState.kt` |

O gráfico, embaixo do título, tem uma barra por quadro: quanto tempo ele ficou na tela. A linha é o tempo que ele deveria ficar; uma barra bem acima dela é um engasgo, de outra cor.

## O que é um quadro perdido

O Qt (o FFmpeg dele, lido no 6.12.1) nunca pula um quadro: um atrasado vai para a saída na hora, junto com o seguinte. A tela só mostra o mais novo a cada desenho. Então **perdido é o quadro decodificado que outro substituiu antes de ir para a tela**. É contado no `videoFrameChanged` (a thread do FFmpeg) e na sincronização da janela (a thread de renderização). Um salto (procurar um ponto do vídeo) não conta.

## Quem trabalha em que thread

- **A thread do modal** (`owl::core::ModalThread`, "statistics"): tudo o que lê o sistema ou pergunta ao Android. Nasce ao abrir e termina ao fechar.
- **A de renderização:** o tempo da GPU e o gráfico. O gráfico lê os números direto do `FrameStats`, então acompanha cada quadro do vídeo sem passar pela interface.
- **A da interface:** recebe os números prontos, uma vez por segundo, e escreve os textos.
- **Fechado**, nada é medido.

## Abordagens (o fundo e o gráfico)

| | Vantagem | Custo |
|---|---|---|
| **Um `QSGRenderNode` com o `owl::gl` (a escolhida)** | é o que foi pedido, um desenho só por quadro, e o gráfico anda sem a interface | o estado do GL é nosso para arrumar |
| Um `ShaderEffect` do Qt | pronto | cada barra passaria pela interface e por um binding |
| Tudo em GLES, com o texto também | nada do Qt | uma fonte própria, sem tradução nem acentos de graça |

O texto continua no Qt Quick. Onde não há OpenGL (os testes sem tela, a casca no navegador), o fundo é um retângulo comum e o gráfico some.

## Fora do escopo

- O uso da CPU do celular inteiro e a carga da GPU em %: o Android não deixa um app ler. O Shizuku deixaria; fica para depois.
- As caches e o clock pela `cpuid`: em ARM ela não os dá.
