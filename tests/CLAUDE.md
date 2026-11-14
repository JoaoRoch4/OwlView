# tests/

Carregado quando se trabalha dentro de `tests/`. Onde e como os testes rodam (na nuvem, não no celular) está no `CLAUDE.md` da raiz.

- Um teste novo é `add_qt_test(<name> <app sources…>)` em `tests/CMakeLists.txt`.
- Nada de raw string literals (`R"(…)"`) num `tst_*.cpp`: com eles, o moc do Termux não achou nenhuma classe `Q_OBJECT` e o link falhou.
