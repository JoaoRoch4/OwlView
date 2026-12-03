# AutorTodo

Nota: este documento é feito pelo autor do projeto e não deve ser editado por IA, a não ser que seja pedido explicitamente, ou para excluir uma tarefa e movê-la para o AutorDone.md.
Este documento tem prioridade sobre o TODO feito por agentes.

## Bugs

*(Nenhum aberto: os quatro de 2026-11-28 estão no `AutorDone.md`, com o Tests verde, e falta conferi-los no celular, na seção "Conferir no celular" abaixo.)*

## Novo

- [ ] botão de limpar a memória no app
- [ ] botão de reiniciar as permissões, e também outro para redefinir o app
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

- [ ] um botão de desligar na barra lateral, que fecha o app e desliga o servidor
- [ ] botão de desligar o servidor e mostrar o token na notificação
- [ ] thumbs de ponta a ponta na tela, e exibir uma thumb vertical inteira
- [ ] em modo vertical, exibir apenas uma thumb no modo coluna, mas ela não está aparecendo inteira; e adicionar o modo de duas colunas apenas se estiver em modo vertical
- [ ] diminuir o tamanho do texto que diz o formato: um texto pequeno no canto inferior direito, com a fonte do app e uma sombra
- [ ] botões do meio da tela: apenas um SVG transparente bem pequeno, com sombra (https://www.svgrepo.com/download/441499/play.svg)
- [ ] tela de log na versão de debug do app, com barra de comandos

## Continuar

- [ ] build em C++, e aposentar o .py quando estiver pronto
  *(2026-12-03: o `buildInteractive/` saiu deste repositório, a pedido do usuário; o port continua como o maestro, em `JoaoRoch4/maestro-build` (o CI dele verde no primeiro push), que ainda roda os passos não portados pelo Python do `maestro/py`.)*

## Pedidos de 2026-11-28, feitos no chat

*(Acrescentados pelo Claude a pedido do usuário: "organiza o autortodo com tudo que tem que fazer".)*

- [ ] atualizar para o JDK 27
  *(Não começado.)* Hoje o Gradle roda no JDK 25 (o `openjdk-25` do Termux, o da nuvem e o do PC), e o Java do APK mira o 17. Antes de trocar, conferir se o Gradle 9.8 e o AGP 9.4 aceitam o 27 e se o Termux já tem o pacote.
- [ ] O download de um post de booru (o plano das tags dos boorus, 2026-11-25)
  *(Só os testes existem: 7 em QSKIP no `tst_downloadmanager`, esperando o código; `TODO.md`, seção Agora.)*

## Pedidos de 2026-12-03, feitos no chat

*(Acrescentados pelo Claude a pedido do usuário: "atualiza os todos", "reorganiza o autor*". Os detalhes de cada um estão no `TODO.md`.)*

- [ ] uma pasta build onde todos os build-* ficam, e o build comum vira build-no-op ("não esqueça da nuvem, que ainda vai ficar na pasta build")
- [ ] uma pasta ready-apk para os APKs assinados
- [ ] o buildApk.py só chama o executável certo
- [ ] buildApk-proot, no futuro
- [ ] o upip no Termux com pacotes compilados ("depois veja uma solução")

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
- **Depois:** os pedidos do usuário deixados para mais tarde: o APK sem o Gradle, o `buildApk-proot`, o mpv na versão de PC, o leitor de documentos e o terminal, a janela de posts dos boorus, os SVGs novos e a wiki.
