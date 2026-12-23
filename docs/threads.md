# As threads do OwlView

Pedidos do usuário de 2026-12-22: "tem que investigar se o ciclo de vida de threads desse app tá certo também", "um watchdog de thread seria interessante, igual tinha no meu player antigo", "você põe a JThread e a QThread na STL, e aí todas são contadas pelo watchdog, mas o tipo muda". A biblioteca é o `owl::async` da owl-stl; o como e o porquê de cada peça está no `CLAUDE.md` de lá.

## As regras

- **Thread nova:** `owl::async::thread<QThread>::create("nome", corpo)` (um `unique_ptr`, a iniciar com `start()`) ou `owl::async::thread<std::jthread>::create("nome", corpo)`. Nunca um `QThread`, `std::thread` ou `std::jthread` cru.
- **Pool:** `owl::external::qt::async::start(pool, "o quê", tarefa)`, nunca `pool.start(…)`. O pool é membro de quem as tarefas tocam, e o destrutor dele espera. Nunca o `QThreadPool::globalInstance()`: ninguém espera por ele antes de o banco sair.
- **Trabalho que grava em disco, em ordem:** um `owl::async::Worker{"nome"}`.
- **RAII:** quem segura a thread é dono dela. O destrutor pede que ela morra (`ask_to_die()`) e espera. Um trabalho longo olha o `owl::async::asked_to_die()` entre os passos.
- **O que ela faz:** um `const owl::async::Busy busy("o quê", limite)` em volta do trabalho, e um `owl::async::heartbeat()` a cada arquivo, quadro ou pacote. O limite é o de um passo.
- **Mutex:** `owl::core::Mutex mutex_{"nome"}` com `OWL_GUARDED_BY` (`docs/thread-safety.md`). **Atômico:** `owl::async::atomic<QThread, int>`. Também há `condition_variable`, `shared_mutex`, `timed_mutex`, `recursive_mutex`, `semaphore`, `promise`/`future`, `latch`, `barrier` e `once_flag` com o mesmo `<QThread>`.
- **Chamada ao Android que pede resposta** (notificação, serviço, foco de áudio: o que mora no Kotlin): cada uma são várias idas e voltas ao processo do Android, e uma levou 1,8 s na tela (2026-12-22). Vai por um `owl::android::notify::LatestCall{"nome"}`, que só roda a última pedida; um serviço com progresso já o tem, no `ProgressNotification`.
- **Um modal que lê ou grava:** um `owl::core::ModalThread` (`src/core/modalthread.h`). A thread nasce quando ele abre e morre quando ele fecha, sem a tela esperar. A tarefa não toca no modal: a resposta vai para o objeto do aplicativo com um `QPointer`.
- **Trabalho na GPU fora do Qt Quick:** uma `owl::glesk::GpuThread` (o `GpuAstc` tem uma, a `astc-owl`). Desde a stl 0.27.0 ela está no registro como as outras, com o job que está fazendo, e o watchdog avisa pelo `gpu_timeout` dela; o `gpu astc: hang` continua no log.
- **Os itens da tela só vivem na thread principal.** O Qt Quick não deixa criar nem mudar um item em outra thread: o que sai dela é a leitura e a conta, nunca a janela.

## O watchdog

`src/core/threadwatch.{h,cpp}`, um no `main()`. Ele escreve um aviso no log quando uma thread passa do limite sem heartbeat, e outro quando ela volta; a da tela tem 1 segundo. Dorme enquanto ninguém trabalha. O `main()` cria o aplicativo como `owl::external::qt::async::WatchedApp<QGuiApplication>`: sem ele, o que trava num toque ou num timer não é visto, porque o Qt avisa que vai dormir antes de tratá-los (0.1.87-beta). Só avisa, nunca reinicia: uma thread de C++ travada não pode ser morta sem deixar travas presas. No fim do app, ele nomeia quem ainda estava trabalhando.

O comando `threads`, na caixa da janela de log ou na ponte de debug, lista todas: o nome, o tipo, o que faz, há quanto tempo, o último heartbeat e se já foi avisada para sair. No debugger, no `perf` e no `top`, os nomes terminam em `-owl` (`info-owl`, `thumbs-owl`), cortados em 15 letras pelo Linux.

## O que a revisão achou (2026-12-22)

- As `QThread` feitas à mão recebiam o pedido de parar e eram esperadas; as pools esperavam no destrutor. Nenhuma ficava para trás.
- **Um erro de verdade:** a janela de info lia no pool global. Fechar o app durante uma leitura deixava a tarefa usar o banco depois de ele ter sido destruído. Agora ela tem a própria thread, e o `main()` espera as dos modais (`ModalThread::finishAll()`) antes de o banco sair.
- **Uma espera na tela:** o destrutor do `AnimatedPicture` espera o quadro que o GIF está decodificando. É um quadro só, e ficou assim.
- **A troca de vídeo travava a tela** (0.1.87 e 0.1.88-beta): a miniatura da notificação era descomprimida na thread da tela (28,3 s em 7 minutos, no debug), e as chamadas ao Android dos três serviços também saíam dela. A imagem é do `NotificationArt` (2 threads) e as chamadas, do `LatestCall`.
- **As miniaturas adiantadas** (0.1.92-beta): com 3 s sem pedido da tela, a `thumbs-ahead` (fotos) e a `thumbs` (vídeos) fazem as miniaturas da galeria que ainda não têm página, da última vista para fora (`AheadPlan`). Param com qualquer pedido da tela, enquanto algo toca, com o decodificador emprestado, com o celular quente (60 s), aos 768 MB de páginas e, fora da tela, se não estiver carregando (`aheadWait`). A `thumbs-2` nunca adianta nada: fica livre para a tela. Quem grava são duas, `thumbs-ktx2` e `thumbs-ktx2-2`; a segunda só trabalha quando a GPU faz o encode.
- **Os sons da interface** (2026-12-23, "Coloca os soms na própria thread"): a `sounds` (`src/presentation/sounds/`) tem um laço de eventos próprio, porque o `QSoundEffect` precisa nascer, tocar e morrer na mesma thread. Com os sons desligados, ela nem nasce.
