# Índice do código: o C++ lido pelo Clang num banco, e a documentação gerada dele — design

2026-11-30. Conversa com o usuário nesta data ("como fazer um programa em c++ que varre os arquivos e indexa em sqlite e atualiza a documentação sem reescrever manualmente, então um agente já confere o db pra encontrar a função em vez de procurar"; "então cria um sub projeto e começa"; "pode ser qualquer db, não só sqlite"; "sim, aí depois cria uns bancos mais complexos adicionando novas classes no código"; "ela é feita quase manualmente por ia"; "sim, transformar trabalho na nuvem em programa local"; "e a IA toda nova ela demora pra entender o código…"; "sim" ao `doc_map`).

> **Desde 2026-12-03 (0.0.11):** o `AppBase` e o `QtObj` não existem mais (decisão do usuário de 2026-12-01). Onde este documento os cita, leia `QObject`; as classes de C++ puro não têm base.

## A intenção

Hoje a documentação do código é feita quase à mão pela IA. O `docs/class-diagram.md` (461 linhas de Mermaid, "herança tirada dos headers") e o `docs/file-index.md` (974 linhas, "regenere ao adicionar ou remover arquivos") são reescritos por um agente a cada mudança, e ficam para trás quando ninguém lembra. Para achar uma função, o agente faz `grep` e lê arquivos inteiros.

E toda IA nova no projeto demora para entender o código e achar as coisas, e continua demorando depois ("e a IA toda nova ela demora pra entender o código e achar as coisas, até depois demora"): ela lê o `CLAUDE.md`, o `AGENTS-QUICKSTART.md` e vários headers só para montar um mapa de cabeça, e cada sessão refaz esse trabalho do zero. O índice precisa responder também a quem ainda não sabe o que perguntar.

O usuário quer **transformar esse trabalho da IA, que roda na nuvem, em um programa local** ("sim, transformar trabalho na nuvem em programa local"): o que um agente refaz a cada mudança, lendo arquivos e reescrevendo listas, um programa faz sozinho, sem gastar uso nem contexto, e sempre do mesmo jeito.

A ideia: um programa em C++ lê o código pelo próprio Clang e grava cada símbolo num banco: onde está, a assinatura, o Javadoc, as bases, os overrides e quem chama quem. Ele se atualiza só com o que mudou. O agente consulta o banco (pelo `owlview-docs`) em vez de procurar, e as partes factuais da documentação saem do banco, sem ninguém reescrevê-las.

## Objetivos

1. **Um subprojeto C++, `codeindex/`**, com o próprio `CMakeLists.txt` (como `tests/`), fora do build do app. Ele lê o C++ de `src/` (o `src/reduce/` incluído) pelo **Clang LibTooling 22**, a partir do `<build>/clangd/compile_commands.json` (um comando por membro dos blocos unity).
2. **O que entra no banco:**
   - **Os símbolos declarados em `src/`:** namespaces, classes, structs, unions, enums e enumeradores, funções e métodos, campos, aliases e variáveis de namespace.
   - **De cada símbolo:** o USR do Clang (a chave: única e estável, uma por sobrecarga), o nome e o nome qualificado, o tipo de símbolo, a assinatura, o acesso, `static`/`virtual`/`const`, a declaração e a definição (arquivo e linha), o dono (classe ou namespace), e o comentário de documentação: o texto cru, o resumo (`getBriefText`) e o resto.
   - **O que só o moc vê**, tirado do `<build>/meta_types/qt6mediaplayerapp_metatypes.json`: as `Q_PROPERTY` (tipo, READ/WRITE/NOTIFY, `CONSTANT`, `FINAL`), os sinais, os slots, os `Q_INVOKABLE` e o nome QML de cada tipo. Esses dados se ligam aos símbolos da AST pelo nome qualificado.
   - **As relações:** base (com o acesso), override, chamada (de função para função, com o local da chamada) e "pertence a".
   - **Os arquivos:** o caminho, o hash do conteúdo e, por unidade de compilação, os headers do repositório que ela inclui.
3. **Incremental:** uma unidade de compilação só é lida de novo quando o hash dela, ou o de um header do repositório que ela inclui, mudou. As linhas dela são trocadas numa transação, e uma execução sem mudança termina em segundos.
4. **O banco atrás de uma interface.** O extrator escreve por uma classe abstrata (`Store`). A primeira implementação é `SqliteStore` (SQLite com FTS5), e outros bancos entram depois como classes novas que a implementam (pedido do usuário).
5. **O `owlview-docs` passa a ler o banco** (a opção A). As ferramentas que o agente já usa (`doc_search`, `doc_symbol`, `doc_file`, `doc_hierarchy`) respondem a partir do SQLite (o `sqlite3` da biblioteca padrão do Python), com o mesmo formato de resposta de hoje. Ganham:
   - **uma ferramenta nova, `doc_callers`:** quem chama uma função e o que ela chama;
   - **a busca pelo FTS5**, com ranking, no lugar da contagem de palavras de hoje.

   Como hoje com o Doxygen, a primeira chamada depois de uma mudança atualiza o índice sozinha, rodando o `codeindex` nativo (incremental).
6. **A documentação gerada do banco:** `codeindex --docs` reescreve só os trechos entre marcadores (`<!-- codeindex:begin <nome> -->` … `<!-- codeindex:end -->`) e deixa intacto o texto ao redor:
   - **`docs/class-diagram.md`:** os blocos Mermaid de herança de cada área. O texto de cada área continua escrito, e a lista de classes de cada área é dada no próprio marcador (as raízes, ou um padrão).
   - **`docs/file-index.md`:** a lista de arquivos de cada pasta, com o resumo do Javadoc do header ao lado de cada `.h`/`.hpp`.

   Um `codeindex --docs --check` sai com erro quando um trecho gerado está velho, para entrar nas verificações (`-C`) depois.
7. **Para uma IA nova se orientar:**
   - **`doc_map`, a primeira ferramenta que um agente chama:** um mapa curto do código gerado do banco (uns 2 a 3 mil tokens). Ele traz as áreas (pastas e as árvores das raízes `AppBase`/`QtObj`), os tipos centrais de cada área (os que mais recebem relações), por onde o app começa (`main`, os tipos expostos ao QML) e o resumo do Javadoc ao lado de cada item.
   - **O impacto de uma mudança:** o `doc_callers` aceita uma profundidade ("quem chama isto, e quem chama esses"), para responder "se eu mexer aqui, o que quebra?".
   - **Uma linha no `CLAUDE.md`** (e no `AGENTS-QUICKSTART.md`): "comece pelo `doc_map`; para achar algo, `doc_search` antes de `grep`".
   - **Como saber se deu certo:** uma sessão nova acha uma função com uma chamada e entende uma área sem ler os headers dela.
8. **Tabelas legíveis do banco** (sugestão do usuário: "o pandas pra montar tabela legível ou uma lib em C++ para Excel"): `codeindex/report.py`, um script uv (PEP 723: `pandas`, `xlsxwriter`, `tabulate`) que lê o banco com `pd.read_sql` e escreve um `.xlsx` com uma aba por visão (os símbolos; as classes por pasta, com quantos membros e quantos sem documentação; as funções mais chamadas; as `Q_PROPERTY` de cada tipo QML), ou as mesmas tabelas em Markdown no terminal (`--md`). O `.xlsx` vai para `.cache/codeindex/` por padrão (é binário; não entra no git).

## Não-objetivos (por enquanto)

- **O QML, o Kotlin, o TypeScript e os `tests/`.** O parser de QML do `docmcp` continua como está. O `doc_qml` não muda.
- **Outros bancos.** Só o SQLite nesta etapa; a interface fica pronta para eles.
- **Um job na nuvem.** O índice e os testes do `codeindex` rodam no celular (nativos, pequenos). Um job no Tests vem depois, com o `libclang-22-dev` do `apt.llvm.org`.
- **Escrever comentários no código.** O `codeindex` só lê `src/`; quem escreve Javadoc continua sendo uma pessoa ou um agente.
- **Exemplos de uso.** Continuam no `TODO.md`.

## Antiobjetivos

- **Um servidor de banco.** O banco é um arquivo: o lmkd mata processo em segundo plano, e o proot pesa.
- **Mexer no build do app:** o configure do Android, o `unity_blocks.py` e os presets não sabem que o `codeindex/` existe.
- **Uma documentação gerada que apaga o que foi escrito.** O `--docs` só toca o que está entre marcadores, e um marcador sem fim é erro, não reescrita.
- **O `owlview-docs` ficar sem resposta** quando o `codeindex` não está compilado ou o índice falhou: nesse caso ele volta ao XML do Doxygen, como hoje, e diz isso no `doc_status`.
- **Esquentar o celular.** Uma indexação completa usa no máximo 3 threads. Pelo `owlview-docs`, ela só começa sozinha se o celular não estiver quente (`phone_status`); senão, a ferramenta responde com o índice que há e avisa.

## Restrições

- **As regras de C/C++ do `~/CLAUDE.md`:** estilo Google (o `.clang-format` da raiz cobre a pasta), CMake com `CMAKE_EXPORT_COMPILE_COMMANDS ON` e a pasta de build `codeindex/build/` (o container, para o clangd), e o `clangd --check` limpo em todo arquivo-fonte.
- **Os scripts do projeto ficam no projeto:** os presets e o que compila o `codeindex` ficam em `codeindex/` e só chamam ferramentas instaladas.
- **Dois lados, a mesma fonte:**
  - **Termux nativo** (onde ele roda de verdade): o LibTooling do `~/llvm-22` (`libclang-cpp.so`, os headers, o `lib/cmake/`) e o SQLite do Termux, pasta `codeindex/build-termux/`, compilado e rodado pelo `native`.
  - **Container:** o `clang-devel` 22.1.8 e o `sqlite-devel` do Fedora (o `sqlite-devel` precisa de `sudo dnf install`), para o clangd e para conferir; ali ele roda, só que devagar.
- **O comando de cada membro vem do build do app**, com o `--target` do Android, o sysroot do NDK e os includes de `<build>`. Por isso o índice exige um build do app configurado e compilado: os `moc_<nome>.cpp` que cada `.cpp` inclui no fim são gerados lá. Sem eles, a ferramenta para com uma mensagem que diz isso.
- **Os headers internos do clang (`stddef.h`…) vêm do resource dir do LLVM 22**, o mesmo do compilador que fez o build. O uso de PCH (`-include-pch`) é tirado dos comandos: um PCH é amarrado ao binário que o fez. Os headers que ele traria entram pelo `-include` do texto, como o CMake já põe.
- **A memória do celular:** um TU com os headers do Qt passa de algumas centenas de MB no Clang, então no máximo 3 threads (`--jobs`, padrão 2).

## As bibliotecas (pesquisadas em 2026-11-30, pedido do usuário: "pesquisa as melhores bibliotecas, pra óbvio que vai ter reflect-cpp e sqlite3"; "c++23")

**C++23**, compilado com o clang 22 nos dois lados. As bibliotecas vêm de um `codeindex/vcpkg.json` próprio (os dois vcpkg estão no commit de 2026-10-30):

- **Clang LibTooling 22**, do sistema (Fedora `clang-devel`, Termux `~/llvm-22`), não do vcpkg (o port `llvm` leva horas).
- **sqlgen 0.6.0** (ORM em cima do **reflect-cpp 0.26.2**, o mesmo do app), com o **`sqlite3` 3.54.1 e a feature `fts5`**. As tabelas são structs; `insert_or_replace`, `begin_transaction`/`commit` e `exec` (o SQL cru: a tabela virtual do FTS5 e os triggers). As features `postgres`, `duckdb` e `mariadb` do port são os bancos seguintes, cada um uma classe nova que implementa `Store`. A interface fica acima do sqlgen porque a busca muda de banco para banco (FTS5, `tsvector`…).
- **CLI11 2.7.2** (subcomandos), **xxHash 0.8.4** (XXH3-128 para os hashes), **Catch2 3.16.1** (testes C++).
- **Sem o inja:** a geração dos documentos é uma edição linha a linha dentro dos marcadores (as linhas de herança e as listas), e o `std::format` basta para ela.
- Sem biblioteca de threads nem de log: `std::jthread` (cada thread com o próprio `ClangTool`) e `std::print`. Sem Boost (o que ele daria, o C++23 e o CLI11 cobrem).
- **Um escritor só:** a documentação do sqlgen não diz se a conexão é thread-safe; as threads do Clang entregam os registros a uma thread que grava.
- **Os relatórios, em Python e não em C++:** pandas 3.1.1 com o xlsxwriter 3.3.5 (pelo uv, conferido no container). Agrupar e pivotar é uma linha no pandas; em C++, o libxlsxwriter 1.2.4 (o melhor dos três do vcpkg; xlnt e OpenXLSX andam parados) escreveria célula por célula.
- **Python (o `docmcp`, pelo uv):** o `sqlite3` da biblioteca padrão (o Python 3.14 tem o FTS5, SQLite 3.51.2). Um banco novo põe o `duckdb` ou o `psycopg` no cabeçalho PEP 723.

## A arquitetura multithread (pedido do usuário: "já pensa numa arquitetura multithread pra ler vários arquivos de uma vez")

```
 hash (paralelo)   fila por custo        N leitores (jthread)                 fila limitada         1 escritor
 ─────────────▶  [maior TU primeiro]  ─▶ ClangTool próprio por TU ──Batch──▶ [2×N lotes] ──────▶ transação por lote
  xxh3 de tudo     (parse_ms da última    corpo de função pulado fora              (contrapressão:      SqliteStore
  o que importa     execução; novo = 1º)  dos arquivos a emitir                     leitor espera)       + FTS no fim
```

- **Leitores:** `N = min(--jobs, 3, MemAvailable / 700 MB)`, pelo menos 1. Cada um pega a próxima unidade de uma fila com um índice atômico e roda um `ClangTool` próprio só para ela (o `ClangTool` não é thread-safe; um por unidade também devolve a memória da AST a cada arquivo). Nada de AST é compartilhado entre threads.
- **A ordem:** a maior unidade primeiro (o `parse_ms` que cada uma levou na execução anterior; uma nova vai na frente). Assim as unidades mais demoradas não ficam por último, com as outras threads paradas esperando.
- **Menos trabalho por unidade:** com o `SkipFunctionBodies` ligado, o `ASTConsumer` pula o corpo de toda função que não está num arquivo cujas linhas a unidade vai gravar (os headers do Qt, os headers já indexados). O clangd faz o mesmo nos preâmbulos. As chamadas só saem dos corpos que restam, que são justamente os que interessam.
- **Um escritor só** (a thread principal): uma fila limitada a `2×N` lotes. Um leitor que encontra a fila cheia espera, e a memória não cresce. Cada lote entra numa transação própria, com as linhas dos arquivos e o hash deles juntos. Uma execução interrompida (lmkd, Ctrl-C) guarda o que terminou, e a seguinte continua dali.
- **Um header lido por várias unidades:** o primeiro lote que traz as linhas dele as grava (e apaga as antigas na mesma transação). Os outros lotes descartam as deles.
- **O que mais roda em paralelo:** os hashes dos arquivos. A leitura do `metatypes.json` vai junto com a primeira unidade.
- **Toda thread é um `std::jthread` dono numa `ManagedThread`** (pedido do usuário: "e sempre std::jthread, com uma classe dona do ponteiro da thread; olha no meu programa ImGui a classe ManagedThread"; "e memory management"). É uma cópia adaptada de `~/projects/my_imgui_sdl3_vulkan/code/core/thread/managed_thread.{hpp,cpp}` (os scripts ficam no projeto): o nome da thread no sistema, um corpo por iteração com o `stop_token`, a exceção de uma iteração guardada sem matar a thread, `request_stop` e `join` no destrutor. Ficam de fora o `ThreadOverwatch` e o restart: um parse do Clang não dá heartbeat no meio, e reiniciar leria o mesmo arquivo de novo. As esperas usam `std::condition_variable_any::wait(lock, stop_token, pred)`, que acorda no `request_stop`.
- **Os objetos da execução têm um dono só, o `MemoryManagement`:** uma cópia adaptada de `code/core/Memory_management.{hpp,cpp}` do mesmo programa. Ele guarda a posse por tipo (`shared_ptr<void>` com o destrutor certo), recusa uma duplicata de um tipo e destrói em ordem inversa, e conta objetos e bytes. Não é singleton: há um por execução, para os testes. A ordem é `Store`, depois a fila de lotes, depois os leitores, e a destruição LIFO junta os leitores antes de soltar a fila e o banco. O orçamento de memória (`MemAvailable`) é uma função à parte: ele escolhe N e faz um leitor esperar antes de pegar outra unidade quando sobram menos de 400 MB.
- **Progresso e parada:** uma linha no stderr por unidade (`[12/120] src/x.cpp 1.4 s`), que o `docmcp` repassa como progresso. Um SIGINT para de distribuir unidades, o escritor termina o lote em curso, e o programa sai com 130.

## As abordagens

**Onde o índice entra:**
- **A, a escolhida:** o `codeindex` vira o motor do `owlview-docs`. Continua um servidor só para o agente, e as ferramentas e o formato das respostas de hoje ficam. O Doxygen fica para o HTML (`--doc`), para a verificação `doxygen` do `doc_lint` e como reserva.
- **B:** um banco e um MCP novos ao lado do `owlview-docs`. Começa mais rápido, mas o agente fica com duas fontes que se sobrepõem.

**O banco:**
- **SQLite, o escolhido, atrás da interface `Store`.** Um arquivo, nenhum servidor, já presente no Termux, no Fedora e no Python. O FTS5 cobre a busca e o `WITH RECURSIVE` a hierarquia e as cadeias de chamada.
- **DuckDB:** colunar e rápido em análises raras aqui; a busca em texto é mais fraca e a biblioteca é maior.
- **Um banco de grafos ou o PostgreSQL:** servidores pesados no celular, para um código de alguns milhares de símbolos.

**O extrator:**
- **LibTooling, o escolhido:** a AST inteira, os USRs, a API de comentários (`RawComment`) e as chamadas.
- **A API C do libclang:** estável, mas com menos da AST (sem o texto formatado dos comentários e com menos sobre templates).
- **O índice do clangd (`.cache/clangd/index`):** binário, feito para o editor, num formato que muda entre versões.

## O que foi decidido

- O nome e o lugar: `codeindex/`, um projeto CMake próprio.
- O banco: `.cache/codeindex/index.db` (ignorado pelo git, como o XML do `docmcp`). Uma tabela `meta` guarda a versão do esquema, e uma versão nova reconstrói tudo.
- A linha de comando, com a saída em JSON (para o `docmcp` ler):
  - `codeindex index --root . --build build [--jobs N] [--full]` imprime o que foi relido, o que foi pulado, os símbolos, os segundos e os erros;
  - `codeindex docs [--check]` reescreve ou confere os trechos gerados.
- Os testes: uma pasta `codeindex/tests/fixtures/` com C++ pequeno (sobrecargas, herança, override, chamadas, Javadoc, um `Q_OBJECT` com o `metatypes.json` de mentira), indexada pelo binário, e testes em Python (`unittest`, como os do `docmcp`) que conferem o banco e o incremental (um arquivo tocado é o único relido). O `docmcp` ganha testes do backend SQLite sobre um banco de fixture.
- Os documentos ganham os marcadores numa só passagem: o texto deles não muda, e só a lista e os blocos Mermaid passam a ser gerados.

## Decisões do Claude (para o usuário conferir)

- Os testes do `codeindex` rodam no celular, não na nuvem: a regra "testes na nuvem" é dos testes do app (lentos, esquentam), e estes são fixtures de poucos arquivos. Um job na nuvem fica para depois.
- O `docs/file-index.md` ganha, ao lado de cada header, o resumo do Javadoc dele: hoje a lista só tem os caminhos.
- O `class-diagram.md` gerado faz só a herança; as setas de uso continuam escritas à mão nesta etapa.
- Sem o `codeindex` compilado, ou com o celular quente, o `owlview-docs` responde pelo que já tem (o banco velho ou o XML do Doxygen) e avisa, em vez de indexar.
- `--jobs` padrão 2, no máximo 3.
- O índice lê o build `build/` (o preset `android`) por padrão; `--build` escolhe outro (`build-termux-max`…).

## O que fica para quem constrói

- As colunas exatas do esquema e os índices, a partir dos objetivos acima.
- Como paralelizar (a própria fila de TUs, ou o `AllTUsExecutor`), dentro do limite de threads.
- O formato do marcador do `class-diagram.md` (como cada área diz quais classes mostra).
- A ordem das relações de uso no diagrama (hoje "tirado de `src/CLAUDE.md` e do código"): nesta etapa o gerador faz só a herança, e as setas de uso continuam escritas.
- O que medir: o tempo de uma indexação completa e de uma vazia no celular, e a memória de pico, para o `--jobs` padrão.
