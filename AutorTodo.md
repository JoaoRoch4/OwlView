# AutorTodo

Nota: este documento é feito pelo autor do projeto e não deve ser editado por IA necessariamente quando for pedido aí sim o agente escreve, seja pedido explicitamente, ou para excluir uma tarefa e movê-la para o AutorDone.md. o documento autordone já é escrito por ia para descrever como foi a solução.

Este documento tem prioridade sobre o TODO feito por agentes. Caso houver falta de metas no documento gerado por iá ou inconsistência às metas devem também ser escritos no documento de a e se tiver alguma inconsistência de prioridade ou meta o que está escrito neste documento e apague no da ia. 

## João 

Por ser escrito por um humano esse documento pode conter erros de português ou da transcrição de texto por voz Caso seja encontrado um erro assim pode corrigir. Como eu sou dislexo muito às vezes eu não vejo os erros. E também é comum eu digitar errado. Não sou uma máquina sou apenas um ser humano. 
Explique a sua tarefa de um modo em que eu possa entender porque muitas vezes o agente trabalha em um framework que eu não entendo, ou ainda estou aprendendo comendo o caso do qt e Qml então uma explicação é sempre boa no sentido de ensinar. Também deixe comentários no código explicando o que esse código faz e como.
Também tenho pouco conhecimento em TS e JS por isso num código nessas línguas eu vou precisar de mais explicação já Python Eu conheço bastante então a explicação pode ser mais complexa. E c++ dispensa comentários né. Mesmo assim explique, principalmente se o caso for vulkan, Open GL, libplacebo que aí eu vou precisar realmente de muita explicação. Também de muita explicação sobre programação de GPU em geral que é uma coisa que eu quase não sei nada principalmente Vulcan ou programação de vídeo que eu acho uma coisa extremamente complexa principalmente o que usa ffmpeg MPV e libplacebo. Áudio também sei muito pouca coisa. bibliotecas de terceiro como reflete CPP e MPV, stb imgui . Mídia em geral é um campo completamente novo para mim ainda.
E se puder também sem um pouco dos comandos do Linux.
Toda vez que um agente cria uma lista de tasks em que eu sugerir a tarefa em si a tarefa deve ser imediatamente anotada neste documento. Quando eu decidir terminar a sessão o que ficou para trás que eu pedi muitas vezes é perdido então anotem aqui se possível.

Bom trabalho.

##agora

Espalhar memorias no arquivos /src para resolver o 200kch e transferir memórias velhas em outros arquivos 
Aprimorar o maestro; ler a doc. Delegado.
Aprimorar a memoria do agente da pasta. Incidente do agente burro. Max contexto sobre o OwlView e ambiente. Delegado.
!!!!![ ] em modo vertical, exibir apenas uma thumb no modo coluna, mas ela não está aparecendo inteira; e adicionar o modo de duas colunas apenas se estiver em modo vertical
Criar uma árvore de classes que viga o vídeo e as thumbnails para que as thumbnails saem todas padrão até a última classe que desenha o texto do título e a caixa preta e o vídeo que gerencia a engenho das tambineios também então aí vai virar um galho e padronizar tanto o player de vídeo quanto o vídeo que toca na thumbnails também e também em plano de fundo e o PIP
2:depois de agora 

[ ] um botão de desligar na barra lateral, que fecha o app e desliga o servidor 
botões do meio da tela: apenas um SVG transparente bem pequeno, com sombra (https://www.svgrepo.com/download/441499/play.svg)
] Depois do OwlView: a notificação de reprodução, um download, uma conversão e o servidor do script.TERMINAR

 botão de desligar o servidor e mostrar o token na notificação
Controles e barra de progresso na noti
- [ ] thumbs de ponta a ponta na tela, e exibir uma thumb vertical inteira
Melhorar o player da thumbnail ver bugs 

3:
Adicionar controles no player da thumbnail 
Adicionar controles na notificação de saída de som do Android
Introduzir modo PIP



## Bugs

O player na thumb é registrado apenas no vídeo e não na thumbnail em si o video da thumbnail também eu volta para o começo e rever o código do IbH porque continua extremamente superior ao código do app Eu quero um comportamento mais parecido com o que o IDH faz.

## Novo
Baixar fotos e gifs pelo aplicativo atravez do gallery-dl com metadata

- [ ] botão de limpar a memória no app
- [ ] botão de reiniciar as permissões, e também outro para redefinir o app
Abrir as permissões na interface do android
- [ ] janela própria de configurações na janela da home, e preservar o painel durante o vídeo
  *(2026-11-28: a janela própria existe desde 2026-11-24, a `TabWindow` com as abas, no `AutorDone.md`; falta preservar o painel durante o vídeo.)*
- [ ] scrollbar opcional (https://www.svgrepo.com/download/389595/interface-ui-scroll-bar-scrollbar.svg)
- [ ] botão para baixo e para o topo (https://www.svgrepo.com/download/439594/chevron-bar-down-square-fill.svg): um SVG como o PgDn do teclado, no canto inferior direito, e ao lado um botão de seta para cima
- [ ] gesto para a esquerda fecha a playlist, e para a direita fecha os arquivos, se estiverem abertos
- [ ] resolução do vídeo na thumb, no canto superior esquerdo
- [ ] bloco para selecionar os arquivos e fazer operações em pilha
- [ ] conexão com o adb e o Shizuku
  *(2026-11-28: hoje o app só pede a permissão do Shizuku, em Configurações → Permissões, e não a usa para nada; nenhuma conexão com o adb.)*
- [ ] acesso a SFTP e SMB 3.1, e escanear a rede

## Substituir

- [ ] diminuir o tamanho do texto que diz o formato: um texto pequeno no canto inferior direito, com a fonte do app e uma sombra
- [ ] tela de log na versão de debug do app, com barra de comandos

## Pedidos de 2026-11-28, feitos no chat

*(Acrescentados pelo Claude a pedido do usuário: "organiza o autortodo com tudo que tem que fazer".)*

- [ ] atualizar para o JDK 27
  *(Não começado.)* Hoje o Gradle roda no JDK 25 (o `openjdk-25` do Termux, o da nuvem e o do PC), e o Java do APK mira o 17. Antes de trocar, conferir se o Gradle 9.8 e o AGP 9.4 aceitam o 27 e se o Termux já tem o pacote.
- !!!!!!![ ] O download de um post de booru (o plano das tags dos boorus, 2026-11-25)
  *(Só os testes existem: 7 em QSKIP no `tst_downloadmanager`, esperando o código; `TODO.md`, seção Agora.)*

## Pedidos de 2026-12-03, feitos no chat

*(Acrescentados pelo Claude a pedido do usuário: "atualiza os todos", "reorganiza o autor*". Os detalhes de cada um estão no `TODO.md`.)*

- [ ] o buildApk.py só chama o executável certo. Jr: 5 dez : no maestro


## Conferir no celular

O que já passou nos testes da nuvem e falta o usuário ver no celular:

- [ ] O Kotlin, que a nuvem não testa: a tela cheia sem a faixa da câmera, as permissões (o painel e as perguntas da abertura) e a taxa da tela.
- [ ] Os quatro bugs de 2026-11-28:
  - o menu de contexto, com sombra e modal;
  - a pergunta Assistir ou Baixar ao abrir um link; FEITO
  - o arquivo de log em `Android/data/com.example.qtmediaplayer/files/logs/`; DESATUALIZADO
  - as miniaturas comprimidas e as sem compressão, que agora ficam lado a lado. Nao sei o estado;
- [ ] O submenu de aspecto no menu do vídeo pausado (Automático, Ajustar, Preencher, 21:9, 16:9 e 4:3: o vídeo ampliado, nunca esticado). NAO ENTENDI 
- [ ] As entregas de 2026-11-23 e 24 (no `AutorDone.md`): o Voltar do Android, as abas das configurações e os ícones no lugar dos emojis. TERMINAR

## O resto


ATUALIZAR
O `TODO.md` (dos agentes) guarda o resto:
- **Testar no celular:** o que foi feito antes e ainda não foi conferido no celular.
- **Depois:** os pedidos do usuário deixados para mais tarde: o APK sem o Gradle, o `buildApk-proot`, o mpv na versão de PC, o leitor de documentos e o terminal, a janela de posts dos boorus, os SVGs novos e a wiki.
