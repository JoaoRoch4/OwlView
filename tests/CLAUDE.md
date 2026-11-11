# tests/

Loaded when working under `tests/`. Where and how the tests run (the cloud, not the phone) is in the root `CLAUDE.md`.

- A new test is `add_qt_test(<name> <app sources…>)` in `tests/CMakeLists.txt`.
- No raw string literals (`R"(…)"`) in a `tst_*.cpp`: Termux's moc then found no `Q_OBJECT` class and the link failed.
