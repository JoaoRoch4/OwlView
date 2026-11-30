# Índice do código: a lista para marcar

Troque `[ ]` por `[x]` quando uma tarefa estiver pronta. Os passos de cada uma estão no plano, `2026-11-30-indice-do-codigo.md`, na seção de mesmo número.

## As tarefas

- [ ] 1. O projeto `codeindex/` compilando nos dois lados (Termux com o `~/llvm-22`, e o container)
- [ ] 2. Os registros, a interface `Store` e o `SqliteStore` (sqlgen + FTS5)
- [ ] 3. Os comandos de compilação: avisa quando estão velhos, conferidos em `src/thumbservice.cpp` e num arquivo de `src/reduce/`
- [ ] 4. O leitor da AST: símbolos, Javadoc, bases, overrides e chamadas
- [ ] 5. O leitor do `metatypes.json`: `Q_PROPERTY`, sinais, slots e invokables
- [ ] 6. A `ManagedThread` e o `MemoryManagement` (do programa ImGui)
- [ ] 7. O `codeindex index`: incremental, N leitores e um escritor, Ctrl+C sai com 130
- [ ] 8. O `owlview-docs` lendo o banco
- [ ] 9. O servidor escolhendo o banco, com a reserva no Doxygen
- [ ] 10. A busca pelo FTS5, o `doc_callers` e o `doc_map`
- [ ] 11. O `codeindex docs`: os trechos gerados do `class-diagram.md` e do `file-index.md`
- [ ] 12. O relatório em pandas (`.xlsx` ou Markdown) e a documentação

## As pendências

- [ ] Push de `089b916`, `e55ae66` e dos commits do design e do plano (dispara o Tests e o X11)
- [ ] Apagar a branch remota `worktree-build-mcp`
- [ ] Reiniciar o `owlview-docs` (`/mcp`): a correção do lint do `static_assert`, e ele não conectou nesta sessão
- [ ] Refazer o build `-Ac` (interrompido às 00:57 de 2026-11-30)
