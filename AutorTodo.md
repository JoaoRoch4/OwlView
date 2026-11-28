# AutorTodo

nota: esse documento é feito pelo autor do projeto e não deve ser editado por ia A não ser que seja explicitamente pedido ou para excluir uma tarefa e mover para o AutorDone.md.
Esse documento tem prioridade sobre o todo feito por agentes.

## Bugs

*(Nenhum aberto: os quatro de 2026-11-28 estão no `AutorDone.md`, com o Tests verde, e falta conferi-los no celular, na seção "Conferir no celular" abaixo.)*

## Novo

- [ ] botao limpar memoria no app
- [ ] botao reiniciar permicoes tambem outra para redefinir o app
- [ ] janela prolria de configuracoes na janela da home e preservar o painel durante o video
  *(2026-11-28: a janela própria existe desde 2026-11-24, a `TabWindow` com as abas, no `AutorDone.md`; falta preservar o painel durante o vídeo.)*
- [ ] scrollbar opcinal  (https://www.svgrepo.com/download/389595/interface-ui-scroll-bar-scrollbar.svg)
- [ ] botao para baixo e topo (https://www.svgrepo.com/download/439594/chevron-bar-down-square-fill.svg) svg como pgdwn no teclado no canto inferior direito e ao lado um botao seta para cima
- [ ] gesto para a esquerda fecha a playlist e direita files se estiverem abertos
- [ ] resolução do video na thumb canto superior esquerdo
- [ ] block para selicionar os arquivos e fez operacoes em pilha
- [ ] coneccao com adb e shisuki
  *(2026-11-28: hoje o app só pede a permissão do Shizuku, em Configurações → Permissões, e não a usa para nada; nenhuma conexão com o adb.)*
- [ ] acesso a sftp, smb 3.1 e escanear a rede

## Substituir

- [ ] um botao de desligar na barra lateral que fecha o app e desliga o servidor
- [ ] boyao de desligar o servidor e mostrar o token na notificacao
- [ ] thumbs de ponta a ponta na tela e exibir um thumb vertical inteira
- [ ] em modo vertical exibir apenas uma thumb no modo coluna mes ela nao aparecendo inteira e adicianar modo duas colunas apes se estiver em modo vertical
- [ ] diminuir o tamalho do texto que diz o formato. um texto pequeno no canto inferior direito com a finte do app e uma sombra
- [ ] botoes do meio da tela apenas um svg trasparente bem pequeno com sombra (https://www.svgrepo.com/download/441499/play.svg)
- [ ] tela de log na versao debug do app com barra de comandos

## Continuar

- [ ] build em c++ e aposentar o .py como done
  *(2026-11-28: o `buildInteractive/` só tem o começo, de 2026-11-17 a 19: o desenho, a linha de comando com os testes dela e um menu ainda em WIP.)*

## Pedidos de 2026-11-28, feitos no chat

*(Acrescentados pelo Claude a pedido do usuário: "organiza o autortodo com tudo que tem que fazer".)*

- [ ] OwlView 0.0.1 ("ai deixa owlview 0.0.1", "faz em kotlim"; e, perguntado se era o pacote, o Gradle ou o Java: "Os dois")
  *(Começado na branch `feat/owlview-package`.)* O pacote `com.rocha.owlview` (chave de release), os depuráveis `com.rocha.owlview.debug` e `com.rocha.owlview.reldebug`, o `VERSION` em 0.0.1, o `android/build.gradle` em Kotlin (`build.gradle.kts`) e todo o Java do Android em Kotlin: `AppLocale`, `YtDlpLines`, `TreePicker`, `HeifDecoder`, `DownloadService`, `ReduceService`, `BridgeService`, `PlaybackService`, `PlayerActivity`. É outro app: o atual continua instalado ao lado, e as playlists, as posições e as configurações não passam sozinhas. A mudança do Emacs no `src/main.cpp` (a organização `"Rocha"` no lugar de `"QtProject"`) vai junto: ela muda onde ficam as configurações, o que só serve a um app novo.
- [ ] organiza os textos em hirarquia de classes do Draw
  *(Não começado.)* Os estilos de texto que o QML escreve à mão (tamanhos, pesos, cores) numa árvore de classes em C++, como a do `Draw` e a das `Animations`.
- [ ] AppBase e QtObj ("cria uma classe chamada AppBase vazia onde tadas herdam", depois "faça uma subclasse QtObj que herda de Appbase agora sem herança e Qobject")
  *(Feitos na 0.0.93; falta um Tests verde.)* O Tests da 0.0.93 falhou por um erro do Claude: o `qtobj.h` saiu herdando dele mesmo. Corrigido na 0.0.94.
- [ ] atualizar pro jdk 27
  *(Não começado.)* Hoje o Gradle roda no JDK 25 (o `openjdk-25` do Termux, o da nuvem e o do PC), e o Java do APK mira o 17. Antes de trocar, conferir se o Gradle 9.8 e o AGP 9.4 aceitam o 27 e se o Termux já tem o pacote.
- [ ] O download de um post de booru (o plano das tags dos boorus, 2026-11-25)
  *(Só os testes existem: 7 em QSKIP no `tst_downloadmanager`, esperando o código; `TODO.md`, seção Agora.)*

## Conferir no celular

O que já passou nos testes da nuvem e falta o usuário ver no celular:

- [ ] O Kotlin, que a nuvem não testa: a tela cheia sem a faixa da câmera, as permissões (o painel e as perguntas da abertura) e a taxa da tela.
- [ ] Os quatro bugs de 2026-11-28:
  - o menu de contexto, com sombra e modal;
  - a pergunta Assistir ou Baixar ao abrir um link;
  - o arquivo de log em `Android/data/com.example.qtmediaplayer/files/logs/`;
  - as miniaturas comprimidas e as sem compressão, que agora ficam lado a lado.
- [ ] O submenu de aspecto no menu do vídeo pausado (Automático, Ajustar, Preencher, 21:9, 16:9 e 4:3: o vídeo ampliado, nunca esticado).
- [ ] As entregas de 2026-11-23 e 24 (no `AutorDone.md`): o Voltar do Android, as abas das configurações e os ícones no lugar dos emojis.
- [ ] Depois do OwlView: a notificação de reprodução, um download, uma conversão e o servidor do script.

## O resto

O `TODO.md` (dos agentes) guarda o resto:
- **Testar no celular:** o que foi feito antes e ainda não foi conferido no celular.
- **Depois:** os pedidos do usuário deixados para mais tarde: o APK sem o Gradle, o mpv na versão de PC, o leitor de documentos e o terminal, a janela de posts dos boorus, os SVGs novos e a wiki.
