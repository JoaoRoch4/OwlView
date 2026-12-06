# buildmcp: o servidor MCP de build do OwlView

Um servidor MCP local (stdio) que junta as skills de build do projeto
(`cloud-builds`, `cloud-tests`, `build-optimization`, `pc-build`) em
ferramentas que o Claude chama direto. Pedido do usuário
em 2026-11-29 ("juntando as skills e tudo que você aprendeu faça um
build-mcp"; depois "cria uma ferramenta de checar e diagnóstico do ccache
… e no gh também").

**Nada é copiado das skills.** O servidor lê em tempo de execução:

- as tabelas de falhas conhecidas dos `SKILL.md` (`Symptom | Cause | Fix`,
  `Mistake | What happens | Instead`), que o `diagnose` e o `cloud_run`
  comparam com um log;
- os gatilhos (`on.push.branches`/`paths`) e os grupos de `concurrency` de
  `.github/workflows/*.yml`, que o `push_check` e o `cloud_dispatch` usam
  para saber o que um push dispara e o que um dispatch cancelaria.

O build local é o maestro (`native maestro B -<letras>`, pelo Bash). Desde
2026-12-05, quando o `buildApk.py` foi para `~/projects/archive/Legacy/`, este
servidor não inicia nem para builds (o usuário: "Tirar só o build local"):
o `local_build` e o `local_build_stop` saíram, e o `local_build_status` lê o
log que o maestro escreve, com os mesmos nomes do `buildApk.py`.

Uma skill ou um workflow editado muda o comportamento do servidor sem
mudar uma linha dele.

## Ferramentas

| Ferramenta | O que faz | Muda algo? |
|---|---|---|
| `phone_status` | adb, status térmico do Android (2+ é quente), temperaturas, memória livre, se um build pesado pode começar | não |
| `local_build_status` | o log da execução mais nova e se o worker está vivo | não |
| `ccache_check` | `where="local"`: o ccache do Termux (ou do PC) com acertos direct/preprocessed, enchimento e cada contador de recusa com causa e correção, contado desde o último baseline (grave um com `rebaseline` antes do build); `where="cloud"`: o resumo do ccache de cada job de um run do GitHub, o cache restaurado e salvo e os `CCACHE_*`; `build_dir`: o último build pelo `.ninja_log` | não (o `rebaseline` grava o baseline) |
| `build_timings` | os blocos mais lentos do último build (`.ninja_log`) e quantos levaram menos de 3 s | não |
| `cloud_runs` | as execuções mais novas, com a variante | não |
| `cloud_run` | passos e tempos, anotações (um timeout só aparece nelas), as linhas do log que importam, e as falhas conhecidas que batem | não |
| `cloud_dispatch` | `gh workflow run`, recusando cancelar uma execução do mesmo grupo sem `replace_running` | sim (gasta minutos) |
| `cloud_wait` | espera pelo status (no máximo 300 s); se continuar, devolve o laço para o `run_in_background` do Bash, que notifica no Termux | não |
| `cloud_caches` | os caches do Actions por prefixo, contra os 10 GB | não |
| `push_check` | o que um push enviaria, os workflows que dispararia e as execuções que cancelaria | não (faz `git fetch`) |
| `diagnose` | um trecho de log ou uma descrição contra as tabelas das skills | não |
| `notify` | uma notificação do Termux (`--id claude-builds`) | sim |

Recursos: `owlview-build://skill/<nome>` devolve o `SKILL.md` de cada skill
de build.

**O que ele não faz, de propósito:** push, apagar caches, desinstalar o app,
assinar com outra chave, rodar os testes no celular (o usuário os quer na
nuvem). Essas decisões são do usuário.

## Limites conhecidos

- Sem adb no celular, a temperatura é desconhecida e o `phone_status` diz
  que um build pesado não pode começar; `native --adb` reconecta.
- "Outro build vivo" só enxerga as execuções do maestro (os `.pid` em
  `logs/`), não outros jobs pesados no Termux (um build do LLVM, por
  exemplo).
- Na nuvem os workflows imprimem `ccache --show-stats`, que não diz por que
  uma chamada não foi cacheável; com `--show-stats -v` o `ccache_check`
  teria os motivos (mudança nos workflows, a decidir).
- Os contadores do ccache do Termux nunca foram zerados: sem baseline, os
  achados são da vida inteira do cache e servem como pista, não como
  diagnóstico. Grave um baseline (`rebaseline`) antes de cada build.
- `diagnose` e `cloud_run` dizem a força de cada correspondência:
  `log text` (um trecho do sintoma está no log) ou `words only` (só palavras
  em comum: uma pista).

## Rodar e testar

O `.mcp.json` da raiz registra o servidor como `owlview-build`
(`uv run --quiet --script buildmcp/server.py`, a partir da raiz). As
dependências (`mcp` 2.x, `pyyaml`) vêm do cabeçalho PEP 723 do `server.py`,
fixadas no `server.py.lock` (`uv lock --script buildmcp/server.py --upgrade`
para atualizar). Ele roda no Python 3.15 do uv (`requires-python >=3.15`,
desde 2026-12-03), nunca no 3.14 do sistema. Responde ao `initialize` em uns 10 s no proot, abaixo dos 30 s
do Claude Code.

- Testes das partes puras: `uv run --python 3.15 --with pyyaml --with 'mcp>=2.3,<3' python -m unittest discover -s buildmcp/tests -t .`
- O servidor de verdade pelo stdio: `uv run --script buildmcp/tests/smoke.py`
  (`--network` também chama as ferramentas do `gh`).
- Pyright strict: o `pyrightconfig.json` da raiz lista `buildmcp` no
  `include`, mas o `"build*"` do `exclude` também casa com `buildmcp`, e o
  `exclude` vence: um `pyright` na
  raiz analisa 0 arquivos dele. Até o `exclude` virar `build`/`build-*`
  (decisão do usuário: liberar o `buildapk/` mostra 22 erros dele), confira
  numa cópia fora de `.claude/` com esse `exclude` trocado e um Python com
  o `mcp` (`pyright --pythonpath <venv>/bin/python`). Em 2026-11-29:
  `buildmcp` e `docmcp`, 28 arquivos, 0 erros.

Mudar o `buildmcp/` não exige subir a `VERSION` (não muda o app).
