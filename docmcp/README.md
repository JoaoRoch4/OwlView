# docmcp: o servidor MCP da documentação do código do OwlView

Um servidor MCP local (stdio), `owlview-docs` no `.mcp.json`, que responde
sobre o código pelo que a documentação dele diz. Pedido do usuário em
2026-11-29 ("cria um code doc mcp"), feito ao lado do `owlview-build`
(`buildmcp/`).

**De onde vem cada coisa:**

- **O C++ de `src/`:** o XML do Doxygen. Um overlay em
  `.cache/docmcp/Doxyfile` faz `@INCLUDE = Doxyfile` e só troca o que um
  índice precisa (XML no lugar de HTML, sem grafos, sem tag file). Assim o
  que o `Doxyfile` do projeto diz sobre `INPUT`, macros (`Q_OBJECT=`,
  `Q_PROPERTY`…) e padrões vale aqui também. O índice fica em
  `.cache/docmcp/xml` (ignorado pelo git; o `-c` do `buildApk.py` não o
  apaga). Ele é refeito sozinho na primeira chamada depois que um arquivo
  de `src/`, o `Doxyfile` ou o `docs/class-diagram.md` muda, ou quando um
  arquivo entra ou sai. A geração vai para uma pasta nova e só substitui a
  antiga no fim. Roda pelo `native` (o Doxygen 1.18 do Termux, uns 7 s) e,
  sem ele, pelo Doxygen 1.16 do container (uns 95 s no proot). O leitor
  aceita o XML dos dois.
- **O QML** (`MediaPlayer`, `MediaControls`, `Config`): o Doxygen não lê
  QML. Os arquivos de cada módulo vêm do `QML_FILES` do `CMakeLists.txt`
  dele (os `qmldir` da árvore estão desatualizados), e um parser de linhas
  lê o tipo raiz, o comentário `//` acima dele e as declarações do objeto
  raiz (`property`, `required property`, `signal`, `function`, `enum`,
  `component`), cada uma com os `//` logo acima. O QML é fortemente
  tipado, então toda declaração já diz os tipos. Quando o QML ganhar o
  doxyqml (`TODO.md`), este parser pode dar lugar ao XML.
- **A hierarquia** vem do XML (`basecompoundref`/`derivedcompoundref`). O
  `doc_symbol` também mostra as linhas do diagrama Mermaid de
  `docs/class-diagram.md` que citam a classe. Esse diagrama é desenhado à
  mão e pode estar atrás do código.

## O banco do `codeindex` ou o Doxygen

O C++ vem do banco do `codeindex/` (`.cache/codeindex/index.db`, a AST do
Clang em SQLite) sempre que ele existe, e do XML do Doxygen só sem ele. O
`docmcp/backend.py` escolhe, nesta ordem:

1. `DOCMCP_BACKEND=doxygen` no ambiente força o Doxygen;
2. sem banco, o Doxygen (`codeindex not built`, ou `no index yet` quando
   há o binário: o primeiro índice é à mão, `codeindex index`);
3. o banco atual (nenhum arquivo de `src/` mais novo que ele);
4. o banco velho com o celular quente (o `phone.state()` do `buildmcp`,
   só no celular): responde sem indexar;
5. o banco velho que o `codeindex.ensure()` não quer atualizar (leitura
   grande, um build rodando, sem binário) ou que falhou ao atualizar:
   responde como está, com o motivo;
6. senão o `ensure()` roda o `codeindex index` e o banco atualizado responde.

O `doc_status` mostra `backend` e `backend_reason`, e toda resposta de um
banco velho diz o porquê no campo `index`. Um banco que não abre cai no
Doxygen. O `doc_lint` lê sempre o Doxygen, porque a verificação `doxygen`
são os avisos dele.

## Ferramentas (todas só leem)

| Ferramenta | O que faz |
|---|---|
| `doc_status` | o índice: qual responde (`backend`, `backend_reason`), quando foi feito, quanto tem, os avisos do Doxygen, o que fica de fora; `rebuild` refaz o do Doxygen ou relê o banco |
| `doc_search` | classes, membros e componentes QML por nome (exato, prefixo, trecho), depois pelas palavras da documentação; `kind` filtra (`class`, `member`, `property`, `signal`, `qml`…) |
| `doc_symbol` | uma classe ou namespace (`DrawText`, `vreduce::Render`) ou um membro (`DrawText::font`): documentação, local, bases e derivadas, linhas do diagrama, membros agrupados (properties, signals, slots, methods, fields, types) |
| `doc_file` | o que um arquivo declara: um `.h`/`.cpp` de `src/` ou um `.qml` de um módulo |
| `doc_hierarchy` | as bases até as raízes (`QObject`, `AppBase`) e as derivadas até `depth` níveis |
| `doc_qml` | um componente QML inteiro, ou a lista de um módulo com a primeira frase de cada um |
| `doc_lint` | as regras de documentação do `CLAUDE.md` (abaixo) sobre `src/` ou sobre `paths` |

Recurso: `owlview-docs://doc/<nome>` devolve `docs/<nome>.md` (`design`,
`class-diagram`, `AGENTS-QUICKSTART`, `file-index`…).

## O `doc_lint`

As regras de "Comentários de documentação em Javadoc" do `CLAUDE.md`:

| Verificação | O que acha |
|---|---|
| `doxygen` | os avisos do Doxygen na última geração do índice (o projeto exige zero) |
| `html` | `<…>` ou `#nome` fora de crases num `/** */`, que o `CLAUDE.md` manda pôr entre crases. Uma tag que o Doxygen conhece vira HTML e `#nome` vira link; uma desconhecida (`<site>`, `<url>`) ele guarda escapada e **sem aviso**, então o log limpo não pega esses casos. Fora das crases ele também troca `--es` por um travessão |
| `first-sentence` | um caminho ou padrão com `<…>` ou `#` na primeira frase, que o `JAVADOC_AUTOBRIEF` transforma no resumo (um caminho simples pode) |
| `line-comment` | um `//` logo acima de uma declaração no escopo de classe ou namespace de um header (dentro do corpo de uma função pode) |
| `undocumented` | declarações públicas sem documentação, menos construtores, destrutores, overrides, `using Base::Base` e os acessores de um `Q_PROPERTY` (a propriedade os documenta). É cobertura, não regra: só roda quando pedido |

Em 2026-11-29 o `src/` dava 12 `html`, 20 `first-sentence`, 56
`line-comment` e 670 `undocumented`. No fim do mesmo dia as três regras
chegaram a zero, o `src/reduce/` (MIT) incluído, com a palavra do usuário.
Um `//` acima de um `static_assert` não conta (o Doxygen não o documenta).

## O que fica de fora

O Kotlin (`android/`), o TypeScript (`src/ts/*.mts`) e os testes: nenhum
dos três está no `INPUT` do `Doxyfile`, e não há parser próprio para eles.

## Rodar e testar

O `.mcp.json` da raiz registra o servidor (`uv run --quiet --script
docmcp/server.py`, a partir da raiz). A única dependência é o `mcp` 2.x
(cabeçalho PEP 723, fixado no `server.py.lock`; `uv lock --script
docmcp/server.py` atualiza). O `initialize` não roda o Doxygen: o índice é
feito na primeira ferramenta que precisa dele.

- Testes (fixtures de XML e de QML, as regras do lint, os módulos reais):
  `python3 -m unittest discover -s docmcp/tests -t .`
- O servidor de verdade pelo stdio, com cada ferramenta no código real:
  `uv run --script docmcp/tests/smoke.py`
- Pyright strict: o `pyrightconfig.json` inclui o `docmcp` e exclui o
  `server.py` e o `tests/smoke.py`, que importam o `mcp`, que o Python do
  sistema não tem. Sem essa exclusão, o `pyright` puro que o `-C` roda
  pararia em 70 erros deles. Os dois ficam checados à mão, numa cópia fora
  de `.claude/` (a pasta oculta de um worktree esconde tudo do pyright),
  com o `exclude` trocado e `pyright --pythonpath <venv com mcp>/bin/python`
  (veja a nota do `buildmcp/README.md`).

Mudar o `docmcp/` não exige recompilar o ELF do `buildApk.py` nem subir a
`VERSION` (não muda o app).
