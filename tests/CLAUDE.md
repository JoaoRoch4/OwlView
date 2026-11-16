# tests/

Carregado quando se trabalha dentro de `tests/`. Onde e como os testes rodam (na nuvem, não no celular) está no `CLAUDE.md` da raiz.

- Um teste novo é `add_qt_test(<name> <app sources…>)` em `tests/CMakeLists.txt`.
- Nada de raw string literals (`R"(…)"`) num `tst_*.cpp`: com eles, o moc do Termux não achou nenhuma classe `Q_OBJECT` e o link falhou.
- **Testes pela tela** (a regra do `CLAUDE.md` da raiz: toda adição é testada também clicando e arrastando).
  - **Ainda não existe a base.** Hoje nenhum teste carrega o QML do app. O primeiro teste de UI monta isso no `tests/CMakeLists.txt`: os módulos QML de que ele precisa (`MediaPlayer`, `MediaControls`, `Config`) e os tipos C++ deles (`io.qt.filenameprovider`), com as mesmas URIs do app, compilados para o teste. Depois, cada teste novo só os reaproveita.
  - **Rodar o QML no teste:** uma `QQuickView` (ou um `QQmlApplicationEngine`) com o componente sob teste e os objetos C++ de verdade (o model, a sessão), em `QT_QPA_PLATFORM=offscreen` como os outros testes. Um stub, como o do `ThumbService`, só entra onde o Android ou o hardware entraria.
  - **Achar o item:** por `objectName`. Ponha um nos botões e nas listas que o teste toca.
  - **Tocar no item:** pelo ponto dele na cena (`item->mapToScene(...)`), com `QTest::mouseClick` na janela.
  - **Arrastar:** `mousePress`, vários `mouseMove` em passos que passem do limiar de arrasto, e `mouseRelease`. Um salto só não vira arrasto. Mover uma playlist ou um item é isso, e o teste confere a ordem nova no model.
  - **Esperar o tempo da UI:** com `QTRY_COMPARE`/`QTRY_VERIFY` ou um `QSignalSpy`, nunca um `qWait` fixo. Os gestos têm tempo próprio: o toque espera 300 ms por um segundo toque, segurar dá 2× em 400 ms, e as animações duram até 1 s.
