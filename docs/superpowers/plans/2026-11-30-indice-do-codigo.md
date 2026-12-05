# Índice do código (`codeindex`): plano de implementação

> **Para agentes:** SUB-SKILL OBRIGATÓRIA: use superpowers:subagent-driven-development (recomendado) ou superpowers:executing-plans para implementar este plano tarefa por tarefa. Os passos usam caixas (`- [ ]`) para acompanhar.

> **Desde 2026-12-03 (0.0.11):** o `AppBase` e o `QtObj` não existem mais (decisão do usuário de 2026-12-01). Onde este documento os cita, leia `QObject`; as classes de C++ puro não têm base.

**Objetivo:** um programa C++23 que lê `src/` pelo Clang 22, grava os símbolos num SQLite (por uma interface `Store`), se atualiza só com o que mudou, alimenta o `owlview-docs` (com `doc_map` e `doc_callers` novos) e gera as partes factuais do `class-diagram.md` e do `file-index.md`.

**Arquitetura:** `codeindex/` é um projeto CMake próprio. N threads leitoras (cada uma com um `ClangTool` por unidade) produzem lotes de registros, e um escritor único grava cada lote numa transação do `SqliteStore` (sqlgen). O `docmcp` lê o banco com o `sqlite3` do Python, monta o mesmo `model.Index` de hoje e só cai no Doxygen quando não há banco. Um script uv com pandas faz as tabelas legíveis.

**Pilha:** C++23 (toda thread é um `std::jthread` dono numa `ManagedThread`), clang 22, Clang LibTooling 22 (`clang-cpp`, `LLVM`), sqlgen 0.6.0 + reflect-cpp 0.26.2 + sqlite3 3.54.1 (`fts5`), CLI11 2.7.2, xxHash 0.8.4, Catch2 3.16.1; Python 3.14 (`sqlite3`, `unittest`), uv, pandas 3.1.1, xlsxwriter 3.3.5, tabulate.

**Design:** `docs/superpowers/specs/2026-11-30-indice-do-codigo-design.md` (leia antes; as seções "A arquitetura multithread" e "As bibliotecas" valem como requisito).

## Restrições globais

- C++23 (`CMAKE_CXX_STANDARD 23`, sem extensões); estilo Google pelo `.clang-format` da raiz; `clang-format --dry-run --Werror` limpo; `clangd --check=<file> --check-locations=false` sem diagnóstico em todo `.cpp`/`.h` de `codeindex/`.
- Comentários de documentação em Javadoc (`/** */`, primeira frase = resumo, `<…>`/`#` entre crases e fora da primeira frase); comentários e mensagens de commit em inglês; tudo o que o usuário vê na conversa, em pt-BR.
- Nenhum `reinterpret_cast`; casts de API C com `std::bit_cast`.
- Os scripts de `codeindex/` só chamam ferramentas instaladas (nada de `~/projects/scripts`).
- Builds pesados pelo `native`, com `-j 3`, um por vez, conferindo o `MemAvailable` antes; nada pesado com o celular quente (`mcp__owlview-build__phone_status`).
- `codeindex/` não muda o app: **nenhum commit deste plano sobe a `VERSION`**, e o build do Android não pode saber que a pasta existe.
- O banco fica em `.cache/codeindex/index.db` (já ignorado: `.cache/`); as pastas `codeindex/build/` e `codeindex/build-termux/` já são ignoradas pela regra `build/` e `build-termux/` do `.gitignore` (confira com `git check-ignore`).
- `--jobs` padrão 2, nunca acima de 3; `N = max(1, min(jobs, 3, MemAvailable / 700 MB))`.
- O comando de cada membro vem de `<build>/clangd/compile_commands.json`; só os arquivos sob `src/` entram (o `src/reduce/` incluído).
- Push só quando o usuário pedir, depois do `push_check`.

## Foco da revisão

1. **Um caminho de compile_commands com o prefixo nativo do rootfs** (`/data/data/com.termux/files/usr/var/lib/proot-distro/containers/fedora/rootfs/home/joao/...`): o arquivo tem que virar `src/x.cpp` relativo, rodando no container ou nativo. Teste na Tarefa 3.
2. **O mesmo header lido por várias unidades na mesma execução:** sem linhas duplicadas em `relation` nem em `symbol`. Teste na Tarefa 7 (`test_header_rows_once`).
3. **Uma execução interrompida no meio** (o lmkd mata o Termux): a seguinte termina o que faltou, sem perder linhas das unidades já gravadas. Teste na Tarefa 7 (`test_resume_after_kill`).
4. **Um arquivo apagado ou renomeado em `src/`:** as linhas dele somem, e as chamadas para ele que estavam em outros arquivos continuam sem quebrar o `doc_callers`. Testes nas Tarefas 7 e 10.
5. **Sem banco, sem binário ou com o celular quente:** o `owlview-docs` continua respondendo (o banco velho ou o Doxygen) e diz o porquê no `doc_status`. Teste na Tarefa 9.

---

### Tarefa 1: o projeto `codeindex/`, compilando nos dois lados

**Arquivos:**
- Criar: `codeindex/CMakeLists.txt`, `codeindex/CMakePresets.json`, `codeindex/vcpkg.json`, `codeindex/src/main.cpp`, `codeindex/tests/test_smoke.cpp`
- Teste: `codeindex/tests/test_smoke.cpp`

**Interfaces:**
- Produz: o alvo `codeindex` (executável) e a biblioteca estática `codeindex_core` (todos os fontes menos `main.cpp`, linkada pelo executável e pelos testes); o alvo de testes `codeindex_tests` (Catch2, registrado no ctest por `catch_discover_tests`); a definição `CODEINDEX_RESOURCE_DIR` (string, `${LLVM_LIBRARY_DIR}/clang/${LLVM_VERSION_MAJOR}`).

- [ ] **Passo 1: o manifesto e o CMake.** `vcpkg.json` com `sqlgen` (sem features), `sqlite3` com as features `fts5` e `math`, `reflectcpp`, `cli11`, `xxhash`, `catch2`, e o `builtin-baseline` igual ao de `../vcpkg.json`. O CMake acha o Clang com `find_package(Clang 22 CONFIG)` e linka os alvos compartilhados `clang-cpp` e `LLVM` (nunca os componentes estáticos). **O Fedora não tem os `libclang*.a`** (conferido: `/usr/lib64` só tem `libclang-cpp.so`), e o `ClangTargets.cmake` confere cada biblioteca importada quando carrega. Por isso, sonde antes os dois lados com um `CMakeLists.txt` de 5 linhas, só com o `find_package` (o Termux tem os `.a` no `~/llvm-22/lib`). Onde ele falhar, a reserva é o `find_package(LLVM 22 CONFIG)` para os includes e o `LLVM_LIBRARY_DIR`, mais o `find_library(CLANG_CPP clang-cpp HINTS ${LLVM_LIBRARY_DIR})` e um alvo `IMPORTED` próprio, mais `sqlgen::sqlgen`, `CLI11::CLI11`, `xxHash::xxhash` e `Catch2::Catch2WithMain` nos testes; `CMAKE_EXPORT_COMPILE_COMMANDS ON`.
- [ ] **Passo 2: os presets.** `linux` (container): binary dir `${sourceDir}/build`, toolchain `$env{VCPKG_ROOT}/scripts/buildsystems/vcpkg.cmake`, `Clang_DIR=/usr/lib64/cmake/clang`, compilador `clang++`. `termux` (nativo): binary dir `${sourceDir}/build-termux`, toolchain `/data/data/com.termux/files/home/vcpkg/scripts/buildsystems/vcpkg.cmake`, triplets `arm64-termux` (alvo e host) com `VCPKG_OVERLAY_TRIPLETS=/data/data/com.termux/files/home/vcpkg-triplets`, `VCPKG_FORCE_SYSTEM_BINARIES=1`, `Clang_DIR=/data/data/com.termux/files/home/llvm-22/lib/cmake/clang`, compilador `/data/data/com.termux/files/home/llvm-22/bin/clang++`, launcher `ccache`. Presets de build e de teste com os mesmos nomes, `jobs: 3`.
- [ ] **Passo 3: o teste que falha.** `test_smoke.cpp`: `TEST_CASE("sqlite has fts5")` abre `sqlgen::sqlite::connect(":memory:")`, roda `exec("CREATE VIRTUAL TABLE t USING fts5(a)")` e `REQUIRE(result)`; `TEST_CASE("libclang parses")` roda `clang::tooling::runToolOnCodeWithArgs(std::make_unique<clang::SyntaxOnlyAction>(), "int f();", {"-std=c++23", "-resource-dir=" CODEINDEX_RESOURCE_DIR})` e `REQUIRE`s o `true`.
- [ ] **Passo 4: o `main.cpp` mínimo** (o CLI11 com `--version`, que imprime `codeindex 0.1.0 (clang <LLVM_VERSION_STRING>)`) e a `codeindex_core` com um fonte vazio que o teste usa.
- [ ] **Passo 5: compilar e testar nativo.** `native sh -c 'cd codeindex && cmake --preset termux && cmake --build --preset termux && ctest --preset termux'`. Passou: `100% tests passed` e `codeindex/build-termux/codeindex --version` mostra `clang 22.1.8`. Se o vcpkg recusar a baseline, a mensagem e a correção (`git merge --ff-only origin/master` no `~/vcpkg`) estão no `CLAUDE.md` da raiz.
- [ ] **Passo 6: configurar no container** (só o configure e as dependências, para o clangd). Antes, o `.clangd` da raiz, que aponta todo arquivo para `build/clangd`, ganha `codeindex/` no `PathExclude` (`(tests|codeindex)/.*`), para o clangd achar o `codeindex/build/compile_commands.json`: `cd codeindex && cmake --preset linux`; depois `clangd --check=codeindex/src/main.cpp --check-locations=false` sem diagnóstico. Precisa do `sudo dnf install sqlite-devel` se o vcpkg reclamar; o `sqlite3` do vcpkg deve bastar.
- [ ] **Passo 7: commit** `codeindex: the project, building on Termux (llvm-22) and in the container`.

### Tarefa 2: registros, a interface `Store` e o `SqliteStore`

**Arquivos:**
- Criar: `codeindex/src/records.h`, `codeindex/src/store.h`, `codeindex/src/sqlitestore.h`, `codeindex/src/sqlitestore.cpp`
- Teste: `codeindex/tests/test_sqlitestore.cpp`

**Interfaces:**
- Produz (em `namespace codeindex`), em `records.h` (structs simples, sem sqlgen):
  - `FileRow {std::string path; std::string hash; std::string kind; std::int64_t parse_ms; std::int64_t indexed_at;}`. O `kind` é `source`, `header` ou `metatypes`.
  - `IncludeRow {std::string tu; std::string header;}`
  - `SymbolRow {std::string usr, kind, name, qualified, signature, access, parent_usr, file; int line; bool is_static, is_virtual, is_const, is_override; std::string brief, doc;}`. O `kind` é um de `namespace class struct union enum enumerator function method constructor destructor field variable alias`; o `access` é `public`, `protected`, `private` ou vazio.
  - `DefinitionRow {std::string usr, file; int line;}`
  - `RelationRow {std::string from_usr, to_usr, to_name, kind, file; int line;}`. O `kind` é `base`, `override` ou `calls`; o `to_name` é o nome qualificado do alvo, preenchido sempre, e é o único dado de um alvo de fora de `src/` (`QObject`).
  - `QtTypeRow {std::string qualified, qml_name, file; int line;}`
  - `QtMemberRow {std::string owner, kind, name, type, read, write, notify, file; int line; bool constant, is_final;}`. O `kind` é `property`, `signal`, `slot` ou `invokable`.
- Produz, em `store.h`: `class Store` com destrutor virtual e os métodos puros
  - `files() -> std::vector<FileRow>` e `includes() -> std::vector<IncludeRow>`;
  - `begin()`, `commit()`, `rollback()`;
  - `forgetFile(const std::string& path)`: apaga as linhas de `symbol`, `definition`, `relation` e `file` daquele arquivo, e as de `include` com aquele `tu`;
  - `forgetQt()`;
  - `put(const FileRow&)` (upsert por `path`), `put(const SymbolRow&)` (upsert por `usr`), e `put` de `IncludeRow`, `DefinitionRow`, `RelationRow`, `QtTypeRow` e `QtMemberRow` (insert);
  - `finish()`, que refaz o FTS e grava `meta.indexed_at`.
- Produz, em `sqlitestore.h`: `std::unique_ptr<Store> openSqlite(const std::filesystem::path& db)`, que cria a pasta e o esquema. Quando `meta.schema_version` difere de `kSchemaVersion` (`constexpr int kSchemaVersion = 1;`), ele apaga todas as tabelas e começa de novo. Os erros saem como `std::runtime_error` com a mensagem do sqlgen.
- Esquema:
  - uma tabela por registro, mais `meta(key PK, value)`;
  - `symbol_fts`: `fts5(qualified, brief, doc, content='<tabela de símbolos>', content_rowid='rowid')`;
  - índices em `symbol(name)`, `symbol(file)`, `relation(to_usr)`, `relation(from_usr)` e `relation(file)`.

- [ ] **Passo 1: os testes que falham** (cada um num `openSqlite` de um arquivo em `std::filesystem::temp_directory_path()`):
  - `TEST_CASE("put and read files")`: dois `FileRow`, `files().size() == 2`, e um segundo `put` do mesmo `path` com outro hash fica uma linha só, com o hash novo;
  - `TEST_CASE("forgetFile removes every row of the file")`: símbolo, definição, relação e include de `src/a.h` e de `src/b.h`; `forgetFile("src/a.h")`; só sobram os de `b`;
  - `TEST_CASE("fts finds a word of a brief")`: `SymbolRow` com `brief = "Turns the screen sideways."`; `finish()`; uma consulta `SELECT qualified FROM symbol_fts WHERE symbol_fts MATCH 'sideways'` devolve o nome;
  - `TEST_CASE("schema version change starts over")`: grava, troca `meta.schema_version` para `0` à mão, reabre; `files().empty()`;
  - `TEST_CASE("rollback keeps nothing")`: `begin`, `put`, `rollback`; nada gravado.
- [ ] **Passo 2: rodar e ver falhar.** `native sh -c 'cd codeindex && cmake --build --preset termux && ctest --preset termux -R store'`. O esperado: erro de compilação (`openSqlite` não existe).
- [ ] **Passo 3: implementar o `SqliteStore`.**
  - **Tabelas:** structs do sqlgen privadas ao `.cpp`, espelhando os registros, com `sqlgen::PrimaryKey<std::string>` em `FileRow::path`, `SymbolRow::usr` e `meta.key`.
  - **SQL:** upsert pelo `insert_or_replace`, transações pelo `begin_transaction`/`commit`/`rollback`, e o FTS, os índices e a consulta do teste pelo `exec`.
  - **Nomes das tabelas:** confira nos headers de `sqlgen/` como o nome é derivado, e use esse nome no `content=` do FTS.
- [ ] **Passo 4: rodar e ver passar** (o mesmo comando, `100% tests passed`).
- [ ] **Passo 5: commit** `codeindex: the records, the Store interface and the SQLite store`.

### Tarefa 3: o banco de compilação e os argumentos

**Arquivos:**
- Criar: `codeindex/src/compiledb.h`, `codeindex/src/compiledb.cpp`, `codeindex/tests/fixtures/compile_commands.json`
- Teste: `codeindex/tests/test_compiledb.cpp`

**Interfaces:**
- Produz:
  - `struct Unit {std::string file; std::filesystem::path absolute; std::vector<std::string> args;}`. O `file` é relativo à raiz (`src/x.cpp`) e o `absolute` é a raiz local mais o `file`.
  - `std::vector<Unit> loadUnits(const std::filesystem::path& compileCommands, const std::filesystem::path& root)`. A raiz nativa de cada entrada é o pai do `directory` dela; o `file` é o caminho tirado dessa raiz. Só entram os que começam com `src/`, e uma entrada sem `src/` (o `cmake_pch.hxx.cxx`) fica de fora.
  - `std::vector<std::string> adjustArgs(std::vector<std::string> args)`:
    - tira `-c`, `-o <x>`, `-MD`, `-MT <x>`, `-MF <x>`, `-Winvalid-pch`, `-fpch-instantiate-templates`, o arquivo de entrada e os pares `-Xclang -include-pch -Xclang <x>` e `-Xclang -fno-pch-timestamp`;
    - mantém `-Xclang -include -Xclang <hxx>`;
    - acrescenta `-fsyntax-only`, `-w`, `-Wno-unknown-warning-option` e `-resource-dir=` `CODEINDEX_RESOURCE_DIR`.

- [ ] **Passo 0: a guarda contra um banco velho.** `std::vector<std::string> staleness(const std::vector<Unit>&, const std::filesystem::path& compileCommands, const std::vector<std::string>& trackedCpp)` devolve um aviso por `src/**/*.cpp` versionado sem entrada, e um quando o `compile_commands.json` é mais velho que o `.cpp`/`.h` mais novo de `src/` (o de 2026-11-25 hoje é). O `index` imprime os avisos no relatório (`warnings`) e indexa o que há. O `--build` padrão é a pasta `build*/` cujo `clangd/compile_commands.json` é o mais novo. Testes: `TEST_CASE("a cpp with no entry is reported")` e `TEST_CASE("an older database is reported")`, com tempos ajustados por `std::filesystem::last_write_time`.
- [ ] **Passo 1: a fixture** `compile_commands.json`, com três entradas copiadas do formato real:
  - o `cmake_pch.hxx.cxx`;
  - um `src/thumbservice.cpp` com o comando cheio (o `-Xclang -include-pch …`, o `-MD -MT -MF`, o `-o`), com `directory` `/data/data/com.termux/files/usr/var/lib/proot-distro/containers/fedora/rootfs/home/joao/projects/QtMediaPlayer/build`;
  - um `src/reduce/render.cpp` com `arguments` em lista.
- [ ] **Passo 2: os testes que falham.**
  - `TEST_CASE("units are src only, relative")`: `loadUnits(fixture, "/x/root")` dá 2 unidades, com `file == "src/thumbservice.cpp"`, `absolute == "/x/root/src/thumbservice.cpp"` e `file == "src/reduce/render.cpp"`.
  - `TEST_CASE("pch and outputs are dropped")`: os `args` ajustados não têm `-include-pch`, `-o`, `-MF` nem `-c`, têm `-fsyntax-only` e o `-resource-dir=…`, e mantêm o `-include` do `cmake_pch.hxx` e todo `-I`/`-isystem`/`-D`.
- [ ] **Passo 3: rodar e ver falhar** (`ctest --preset termux -R compiledb`, erro de compilação).
- [ ] **Passo 4: implementar.** Leia o JSON com o `rfl::json::read` (o campo `command` partido no estilo do shell, ou a lista `arguments`).
- [ ] **Passo 5: rodar e ver passar.**
- [ ] **Passo 6: o teste com unidades de verdade** (antes de seguir: as Tarefas 4 a 7 dependem destes argumentos). Um programinha de teste (`codeindex/tests/print_args.cpp`, um alvo à parte) imprime o `adjustArgs` de uma unidade. Rode, nativo, `~/llvm-22/bin/clang++ <args> -fsyntax-only` em dois membros reais: um `.cpp` com `Q_OBJECT` (`src/thumbservice.cpp`) e um de `src/reduce/`. Passou: os dois saem com 0, sem `error:`. Se um falhar (o `-include` do `cmake_pch.hxx`, o sysroot, o resource dir, os `moc_*.cpp`), corrija o `adjustArgs` e acrescente o caso ao teste da fixture.
- [ ] **Passo 7: commit** `codeindex: units from the clangd database, the arguments for a syntax-only parse`.

### Tarefa 4: o leitor da AST

**Arquivos:**
- Criar: `codeindex/src/batch.h`, `codeindex/src/parser.h`, `codeindex/src/parser.cpp`, `codeindex/src/signature.h`, `codeindex/src/signature.cpp`, `codeindex/tests/fixtures/src/lamp.h`, `codeindex/tests/fixtures/src/lamp.cpp`, `codeindex/tests/fixtures/src/desklamp.h`, `codeindex/tests/fixtures/qt.h`
- Teste: `codeindex/tests/test_parser.cpp`

**Interfaces:**
- Consome: `Unit` (Tarefa 3), os registros (Tarefa 2).
- Produz:
  - `struct Batch {std::string tu; std::vector<SymbolRow> symbols; std::vector<DefinitionRow> definitions; std::vector<RelationRow> relations; std::vector<std::string> includes; std::vector<std::string> errors; std::int64_t parse_ms;}`. Os `includes` são relativos à raiz e só de `src/`.
  - `Batch parseUnit(const Unit&, const std::filesystem::path& root, const std::function<bool(const std::string&)>& emit)`. O `emit` diz de quais arquivos relativos o lote traz linhas.
  - `std::string firstSentence(std::string_view text)`: até o primeiro `.`, `!` ou `?` seguido de espaço ou do fim, ignorando os que estão entre crases.

O que o visitor grava (e o que os testes conferem):
- **Declarações:** uma por USR (`clang::index::generateUSRForDecl`) na declaração canônica. A linha vai para o arquivo da canônica, e a definição, quando é outra, vira `DefinitionRow`. **O `emit` vale por linha, pelo arquivo de cada uma:** o `SymbolRow` pelo arquivo da canônica, o `DefinitionRow` pelo arquivo da definição, e a `RelationRow` pelo arquivo do `file` dela. Assim, mexer em `a.cpp` sem mudar `a.h` regrava as definições e as chamadas de `a.cpp`.
- **O que fica de fora:** declarações implícitas, de expansão de macro (`getLocation().isMacroID()`, o que tira os membros que o `Q_OBJECT` gera), de lambdas, de instanciações implícitas de template, e as que estão em arquivos fora de `src/` ou recusados pelo `emit`.
- **A assinatura** (`signature.cpp`):
  - de uma função: `ret nome(tipo a, tipo b) const`;
  - de uma classe: `class X : public A, private B`;
  - de um campo ou variável: `tipo nome`;
  - de um enum: `enum class X : base`;
  - de um alias: `using X = tipo`.

  Os tipos saem impressos com a `PrintingPolicy` do contexto e `SuppressScope = false`.
- **O comentário:** `doc` é o `RawComment::getFormattedText` (o `/** */` acima ou o `/**< */` ao lado), e `brief = firstSentence(doc)`.
- **As relações:**
  - `base`: uma por base direta, com `to_name` qualificado mesmo para `QObject`;
  - `override`: uma por `overridden_methods()`, inclusive para fora de `src/`;
  - `calls`: de um `CallExpr` com `getDirectCallee()` cuja declaração canônica esteja em `src/`, a partir da função nomeada que o contém (a lambda conta como a função de fora), com o arquivo e a linha da chamada.
- **O `SkipFunctionBodies`:** fica ligado, e o `ASTConsumer::shouldSkipFunctionBody(Decl*)` pula o corpo de toda função cujo arquivo não está em `src/` ou é recusado pelo `emit`.
- **Os `includes`:** depois do parse, os arquivos do `SourceManager` que estão sob `root/src`, menos a própria unidade.
- **Os erros:** um erro de parse (diagnóstico `error`) vai para `errors` como `arquivo:linha: mensagem`, e o lote continua com o que deu para ler.

- [ ] **Passo 1: as fixtures.**
  - `qt.h` define `Q_OBJECT` como uma macro que declara `static const int staticMetaObject; virtual int qt_metacall(int);` e um `class QObject { public: virtual ~QObject(); virtual bool event(int); };`.
  - `lamp.h` tem:
    - `class Lamp : public QObject`, com `Q_OBJECT`, um `/** The light. Kept in \`lamp/<id>.json\`. */` acima;
    - `void glow(int ms);` e `void glow(int ms, int times);`, os dois documentados;
    - `bool event(int e) override;`;
    - `int level_ = 0; /**< The level, 0 to 100. */`.
  - `desklamp.h` tem `class DeskLamp : public Lamp`.
  - `lamp.cpp` define os dois `glow`, com o de dois parâmetros chamando o de um dentro de uma lambda, e `bool Lamp::event(int e) { glow(e); return true; }`.
- [ ] **Passo 2: os testes que falham.** Uma `Unit` montada à mão: `args = {"clang++", "-std=c++23", "-I<fixtures>", "-resource-dir=" CODEINDEX_RESOURCE_DIR, "-fsyntax-only", "<fixtures>/src/lamp.cpp"}`, com raiz `<fixtures>` e `emit` sempre `true`.
  - `TEST_CASE("two overloads, two USRs")`: dois `SymbolRow` com `qualified == "Lamp::glow"`, USRs diferentes, e assinaturas `void glow(int ms)` e `void glow(int ms, int times)`.
  - `TEST_CASE("doc and brief")`: o `Lamp` tem `brief == "The light."`, e o `doc` contém `` `lamp/<id>.json` ``; o `level_` tem `brief == "The level, 0 to 100."`.
  - `TEST_CASE("relations")`: `base` de `Lamp` para `to_name == "QObject"`; `override` de `Lamp::event` para `QObject::event`; `calls` de `glow(int, int)` para o USR de `glow(int)`, vindo da lambda; `calls` de `Lamp::event` para `glow(int)`.
  - `TEST_CASE("macro members are not symbols")`: nenhum símbolo `staticMetaObject` ou `qt_metacall`.
  - `TEST_CASE("definitions")`: os dois `glow` têm `DefinitionRow` em `src/lamp.cpp`, e o `SymbolRow` deles está em `src/lamp.h`.
  - `TEST_CASE("includes")`: `includes == {"src/lamp.h"}` (o `qt.h` está fora de `src/`).
  - `TEST_CASE("emit filter")`: com `emit = [](auto& f){ return f == "src/lamp.cpp"; }`, nenhum `SymbolRow` de `src/lamp.h`, mas as `calls` **e os dois `DefinitionRow`** de `lamp.cpp` continuam.
  - `TEST_CASE("first sentence")`: `firstSentence("The light. Kept in x.") == "The light."` e `firstSentence("Reads \`a.b\` fast. More.") == "Reads \`a.b\` fast."`.
- [ ] **Passo 3: rodar e ver falhar** (`ctest --preset termux -R parser`).
- [ ] **Passo 4: implementar** `parseUnit`. Use um `ClangTool` sobre um `FixedCompilationDatabase`/`CompilationDatabase` próprio com os `args` da unidade, uma `FrontendAction` cujo `CreateASTConsumer` devolve o consumer com o visitor, e `FrontendOptions::SkipFunctionBodies = true` ajustado no `BeginInvocation`.
- [ ] **Passo 5: rodar e ver passar.**
- [ ] **Passo 6: commit** `codeindex: the AST reader: symbols, docs, bases, overrides and calls`.

### Tarefa 5: o leitor do `metatypes.json`

**Arquivos:**
- Criar: `codeindex/src/metatypes.h`, `codeindex/src/metatypes.cpp`, `codeindex/tests/fixtures/metatypes.json`
- Teste: `codeindex/tests/test_metatypes.cpp`

**Interfaces:**
- Produz: `struct QtRows {std::vector<QtTypeRow> types; std::vector<QtMemberRow> members;}` e `QtRows readMetatypes(const std::filesystem::path& json, const std::filesystem::path& root)`.
  - Lê com o `rfl::json::read<…, rfl::DefaultIfMissing>`, porque nem toda entrada tem `inputFile`.
  - O `file` de um tipo é `src/<inputFile>` quando esse arquivo existe sob a raiz, e senão o primeiro `src/**/<inputFile>`.
  - O `qml_name` é o valor da classInfo `QML.Element`, `auto` vira o `className`, e um tipo sem ela fica com `qml_name` vazio.
  - Os membros:
    - `properties` viram `property`, com tipo, read, write, notify, `constant` e `final`;
    - `signals` viram `signal`, `slots` viram `slot` e `methods` viram `invokable`; o `type` deles é o `returnType`, e a assinatura entra no `name` como `nome(tipo a, tipo b)`.

- [ ] **Passo 1: a fixture.** Uma cópia reduzida do formato real (`build/meta_types/qt6mediaplayerapp_metatypes.json`), com três entradas:
  - um gadget `HomeItem` (`QML.Element: homeItem`, duas propriedades);
  - um `Lamp`, com `QML.Element: auto`, uma propriedade `level` (`READ level NOTIFY levelChanged`, `final`), um sinal `levelChanged()` e um método `glow(int ms)`;
  - uma entrada sem `inputFile`.
- [ ] **Passo 2: os testes que falham.**
  - `TEST_CASE("types and qml names")`: 2 tipos com nome; o `Lamp` tem `qml_name == "Lamp"`, e o `HomeItem` tem `"homeItem"`.
  - `TEST_CASE("members")`: a propriedade `level` com `notify == "levelChanged"` e `is_final`; o sinal `levelChanged()`; o invokable `glow(int ms)`.
- [ ] **Passo 3: ver falhar; implementar; ver passar** (`ctest --preset termux -R metatypes`).
- [ ] **Passo 4: commit** `codeindex: Q_PROPERTY, signals, slots and invokables from the metatypes`.

### Tarefa 6: `ManagedThread` e `MemoryManagement` (do programa ImGui do usuário)

**Arquivos:**
- Criar: `codeindex/src/managedthread.h`, `codeindex/src/managedthread.cpp`, `codeindex/src/memorymanagement.h`, `codeindex/src/memorymanagement.cpp`, `codeindex/src/memorybudget.h`, `codeindex/src/memorybudget.cpp`
- Teste: `codeindex/tests/test_threads.cpp`
- Leia antes (só leitura): `~/projects/my_imgui_sdl3_vulkan/code/core/thread/managed_thread.{hpp,cpp}` e `~/projects/my_imgui_sdl3_vulkan/code/core/Memory_management.{hpp,cpp}`. Copie a ideia e o contrato, não o arquivo: o estilo aqui é Google, com Javadoc, sem o `ThreadRegistry`/`ThreadOverwatch` e sem singleton.

**Interfaces:**
- Produz (em `namespace codeindex`):
  - **`class ManagedThread`**, não copiável e não movível:
    - `struct Config {std::string name;}`, com o nome truncado em 15 caracteres (o limite do `pthread_setname_np`);
    - `using IterationFn = std::function<void(const std::stop_token&, ManagedThread&)>;`;
    - **o construtor:** `ManagedThread(Config, IterationFn, std::stop_token outer = {})`. Com um `outer` que pode parar, um `std::stop_callback` repassa a parada ao `jthread` próprio;
    - **os métodos:** `request_stop()`, `joinable() const`, `name() const`, `set_status(std::string key, std::string value)`, `status() const -> std::map<std::string, std::string>` (uma cópia, sob mutex) e `errors() const -> std::vector<std::string>`;
    - **o destrutor:** `request_stop()` e depois `join()`;
    - **o laço:** `while (!st.stop_requested())`, com o corpo de cada iteração dentro de um `try`. Uma exceção entra em `errors()` como `<name>: <what>` e o laço continua. O nome vai ao sistema no começo do `run`.
  - **`class MemoryManagement`**, não copiável:
    - **`template <class T, class... A> T& Push(std::string_view name, A&&... args)`:** quando o tipo já existe, devolve o existente sem construir;
    - **`template <class T> T& Adopt(std::string_view name, std::unique_ptr<T>)`:** com a mesma recusa de duplicata;
    - **`template <class T> T* Get() const`** e **`template <class T> void Release()`**;
    - **`void ReleaseAll()`:** solta de trás para a frente, e o destrutor a chama;
    - **`std::size_t objectCount() const`** e **`std::size_t totalBytes() const`** (a soma dos `sizeof(T)`);
    - **o nome do tipo:** um `std::string_view` tirado do `__PRETTY_FUNCTION__`, como o `TypeNameOf` do original;
    - **com `verbose`:** as linhas de criação e de soltura vão para o stderr.
  - **`memorybudget.h`:**
    - `std::int64_t availableKb()`: o `MemAvailable` de `/proc/meminfo`, ou -1;
    - `int readersFor(int jobs, std::int64_t availKb)`: `max(1, min(jobs, 3, availKb / (700*1024)))`; com `availKb < 0`, `clamp(jobs, 1, 3)`;
    - `bool roomForAnother(std::int64_t availKb)`: `availKb < 0 || availKb >= 400*1024`.

- [ ] **Passo 1: os testes que falham** (`test_threads.cpp`). Todo teste que pode travar falha se o destrutor levar mais de 1 s, medido com `steady_clock`.
  - `TEST_CASE("runs until stopped")`: o corpo incrementa um `std::atomic<int>`; ao chegar a 3, o destrutor volta.
  - `TEST_CASE("one-shot stops itself")`: o corpo chama `self.request_stop()`, e há uma iteração só.
  - `TEST_CASE("a throw keeps the thread")`: a primeira iteração lança `std::runtime_error("boom")`, e a segunda conta; `errors() == {"t: boom"}`.
  - `TEST_CASE("outer stop stops it")`: `request_stop()` num `std::stop_source` de fora; o destrutor volta em menos de 1 s.
  - `TEST_CASE("a wait wakes on stop")`: o corpo espera numa `std::condition_variable_any` com `wait(lk, st, []{ return false; })`, e o `request_stop()` a acorda.
  - `TEST_CASE("name is cut to 15")`: o `name()` de `"abcdefghijklmnopqrstu"` é `"abcdefghijklmno"`.
  - `TEST_CASE("Push twice is one object")`: o mesmo endereço, e `objectCount() == 1`.
  - `TEST_CASE("ReleaseAll is LIFO")`: `A` e depois `B`, que anotam o destrutor num vetor; a ordem é `{"B", "A"}`.
  - `TEST_CASE("Release destroys now")` e `TEST_CASE("totalBytes sums sizeof")`.
  - `TEST_CASE("readers for the memory")`: `readersFor(2, 4<<20) == 2`, `readersFor(3, 1<<20) == 1`, `readersFor(5, 8<<20) == 3`, `readersFor(2, -1) == 2` e `roomForAnother(300*1024) == false`.
- [ ] **Passo 2: ver falhar** (`native sh -c 'cd codeindex && cmake --build --preset termux && ctest --preset termux -R threads'`).
- [ ] **Passo 3: implementar** as três peças. Nenhum `std::thread` cru em `codeindex/`: `grep -rnw "std::thread" codeindex/src` não acha nada.
- [ ] **Passo 4: ver passar.**
- [ ] **Passo 5: commit** `codeindex: ManagedThread and MemoryManagement, adapted from the user's ImGui program`.

### Tarefa 7: o índice incremental e multithread, e o comando `index`

**Arquivos:**
- Criar: `codeindex/src/indexer.h`, `codeindex/src/indexer.cpp`, `codeindex/src/hashing.h`, `codeindex/src/hashing.cpp`, `codeindex/tests/test_index.py`, `codeindex/tests/fixtures/project/` (um mini repositório: `src/a.h`, `src/a.cpp`, `src/b.cpp` incluindo `a.h`, `build/clangd/compile_commands.json` gerado pelo teste, `build/meta_types/x_metatypes.json`, `build/MediaPlayerApp_autogen/include/`)
- Modificar: `codeindex/src/main.cpp`, `codeindex/CMakeLists.txt` (registrar `test_index.py` no ctest: `python3 -m unittest codeindex/tests/test_index.py`, com `CODEINDEX_BIN` no ambiente)
- Criar também: `codeindex/src/batchqueue.h` (a fila limitada de lotes)
- Teste: `codeindex/tests/test_index.py`

**Interfaces:**
- Consome: `Store`/`openSqlite` (T2), `loadUnits`/`adjustArgs` (T3), `parseUnit`/`Batch` (T4), `readMetatypes` (T5), `ManagedThread`/`MemoryManagement`/`readersFor`/`roomForAnother` (T6).
- Produz:
  - `std::string hashFile(const std::filesystem::path&)`: o XXH3-128 em hexadecimal, ou vazio se o arquivo não existe.
  - `struct IndexOptions {std::filesystem::path root, build, db; int jobs = 2; bool full = false;}`
  - `struct IndexReport {int units, reparsed, skipped, symbols, jobs; double seconds; std::vector<std::string> removed, errors; bool interrupted;}`
  - `IndexReport runIndex(const IndexOptions&, MemoryManagement&)` (o `Store` vem de `mm.Get<Store>()`); o `IndexReport` ganha `std::vector<std::string> warnings` (o `staleness` da Tarefa 3)
  - A linha de comando `codeindex index [--root .] [--build build] [--db .cache/codeindex/index.db] [--jobs 2] [--full]`, que imprime o `IndexReport` em JSON (`rfl::json::write`) no stdout e o progresso `[i/n] <file> <s> s` no stderr. Os códigos de saída: 0 quando terminou, 1 com erro de uso ou com banco de compilação ausente, 130 quando foi interrompido.

**O algoritmo** (a seção multithread do design manda):
1. **Pré-condições:** sem `<build>/clangd/compile_commands.json` ou sem `<build>/MediaPlayerApp_autogen/include`, ele sai com 1 e com a mensagem `no <path>: configure and build the app first (./buildApk.py, or native cmake --preset android && cmake --build --preset android -j 3)`.
2. **Os hashes, em paralelo** (N threads): de cada unidade, de cada header de `includes()` e de cada `files()`. O que era conhecido e não existe mais vai para `removed`.
3. **Os arquivos sujos:** `dirty` é o que mudou de hash, o que é novo e o `removed`. Com `--full` ou com o esquema recomeçado, tudo é sujo. A unidade é relida se ela mesma, ou um header seu de `includes()`, é sujo, ou se ela não tem includes gravados.
4. **A fila:** as unidades relidas em ordem de `parse_ms` decrescente (sem `parse_ms`, na frente). `N = max(1, min(jobs, 3, MemAvailable/700MB))`, lido de `/proc/meminfo`. Os leitores são `ManagedThread`s (T6), cada uma com o próprio `std::jthread` e o `outer` ligado ao `std::stop_source` do SIGINT, guardadas numa `ReaderPool` (`std::vector<std::unique_ptr<ManagedThread>>`). Cada iteração pega o próximo índice por um `std::atomic<size_t>` (fim da fila: `self.request_stop()`). Antes de pegar outro índice, o leitor espera em fatias de 500 ms, pelo `wait_for(lk, st, 500ms, pred)`, enquanto `roomForAnother(availableKb())` for falso e houver outro leitor trabalhando. O `set_status("unit", file)` alimenta a linha de progresso. O `emit` de cada um é `dirty.contains(f) || !conhecido(f)`.
5. **A fila de lotes:** limitada a `2×N` (`BatchQueue`: `std::mutex` e `std::condition_variable_any`, com `push`/`pop` esperando pelo `stop_token`). A thread principal é o escritor. A cada lote:
   - abre a transação (`begin`);
   - para cada arquivo cujas linhas o lote traz e que ninguém reivindicou nesta execução, faz `forgetFile` e depois os `put`s, e marca o arquivo como reivindicado; as linhas de arquivos já reivindicados são descartadas;
   - faz `forgetFile(tu)` só nos includes antigos (via `forgetFile` da unidade, que já entra no passo anterior), e grava os includes novos, os `FileRow`s com os hashes e o `parse_ms` da unidade;
   - fecha a transação (`commit`).
6. **No fim:** cada arquivo de `removed`, ou sujo e não reivindicado, recebe `forgetFile`. Se o hash do `metatypes.json` mudou: `forgetQt()`, os `put`s do `readMetatypes` e o `FileRow` dele com `kind = "metatypes"`. Depois `finish()`.
6b. **No caminho da interrupção também:** `forgetFile` dos removidos e `finish()` (o FTS de conteúdo externo velho devolve rowids errados).
7. **A posse:** o `main.cpp` faz `MemoryManagement mm`, `mm.Adopt<Store>("store", openSqlite(db))`, e o `runIndex` faz `mm.Push<BatchQueue>("batches", 2*N)` e depois `mm.Push<ReaderPool>("readers", …)`. A ordem LIFO junta os leitores antes de soltar a fila e o banco. Antes de voltar, o `runIndex` faz `mm.Release<ReaderPool>()` e `mm.Release<BatchQueue>()` (o `Push` recusa duplicata, e uma segunda chamada receberia o conjunto morto). Por isso o `runIndex` recebe o `MemoryManagement&`: `IndexReport runIndex(const IndexOptions&, MemoryManagement&)`, com o `Store` em `mm.Get<Store>()`.
8. **Interrupção:** o SIGINT liga uma `std::atomic<bool>`. O `std::stop_source` pede a parada às `ManagedThread`s, que param de pegar unidades, o escritor grava os lotes que já chegaram, e `interrupted = true` faz a saída ser 130.

- [ ] **Passo 1: os testes que falham** (`unittest`; cada teste copia `fixtures/project` para uma pasta temporária, escreve ali o `compile_commands.json` com os caminhos dela e roda `CODEINDEX_BIN index --root <tmp> --build <tmp>/build --db <tmp>/i.db`):
  - `test_first_run_reads_all`: `reparsed == 2`, `skipped == 0`; o banco tem `a.h`'s `A::run` com o `brief` da fixture.
  - `test_second_run_reads_nothing`: a segunda execução dá `reparsed == 0`.
  - `test_touching_a_cpp_rereads_only_it`: muda `b.cpp`; `reparsed == 1`.
  - `test_header_change_rereads_includers`: muda `a.h`; `reparsed == 2`.
  - `test_header_rows_once`: depois de duas execuções completas, `SELECT COUNT(*) FROM relation GROUP BY from_usr, to_usr, kind, file, line HAVING COUNT(*) > 1` não devolve nada, e cada USR aparece uma vez em `symbol`.
  - `test_removed_file`: apaga `b.cpp` e a entrada dele; `"src/b.cpp" in removed`, e nenhuma linha com `file = 'src/b.cpp'`.
  - `test_resume_after_kill`: roda com `--jobs 1`, manda SIGINT ao processo logo depois da primeira linha `[1/` do stderr, e confere a saída 130; a execução seguinte dá `reparsed == 1` e o banco fica igual ao de uma execução completa (mesmo número de símbolos).
  - `test_missing_build_says_so`: sem `build/clangd/compile_commands.json`, sai com 1, e o stderr contém `configure and build the app first`.
  - `test_incremental_equals_full` (**o teste que vale por todos**): depois de cada cenário (mexer num `.cpp`, mexer no header, apagar um arquivo, interromper e continuar), o dump de todas as tabelas, ordenado e sem `indexed_at`, é igual ao de um `--full` num banco novo.
  - `test_metatypes`: `qt_member` tem a propriedade da fixture; uma segunda execução sem mudança não duplica.
- [ ] **Passo 2: ver falhar** (`native sh -c 'cd codeindex && cmake --build --preset termux && ctest --preset termux -R index'`).
- [ ] **Passo 3: implementar** `hashFile`, `runIndex` e o subcomando `index` no `main.cpp`.
- [ ] **Passo 4: ver passar** (os nove testes, mais os C++ de antes).
- [ ] **Passo 5: no código de verdade, medido.** Confira o `phone_status` (não quente) e o `MemAvailable`, depois rode `native sh -c '/usr/bin/time -v codeindex/build-termux/codeindex index --jobs 2' 2>&1 | tail -25`, depois outra vez sem mudança. Anote no `codeindex/README.md` (Tarefa 12): o tempo completo, o tempo vazio, o pico de memória (`Maximum resident set size`), quantos símbolos e quantos `errors`. Um `errors` que não seja vazio é investigado antes de seguir; o esperado é zero, porque o build do app compila.
- [ ] **Passo 6: commit** `codeindex index: incremental, N readers and one writer, a transaction per unit`.

### Tarefa 8: o `docmcp` lendo o banco

**Arquivos:**
- Criar: `docmcp/sqlindex.py`, `docmcp/codeindex.py`, `docmcp/tests/fixtures/index.sql`, `docmcp/tests/test_sqlindex.py`
- Modificar: `docmcp/model.py` (`Index` ganha `@classmethod of(cls, compounds: list[Compound]) -> Index`; o `__init__(folder)` passa a chamá-lo)
- Teste: `docmcp/tests/test_sqlindex.py`, e um teste a mais em `codeindex/tests/test_index.py`

**Interfaces:**
- Produz:
  - `docmcp.sqlindex.load(db: Path) -> SqlIndex`, onde `SqlIndex(model.Index)` guarda `db`. A montagem dos `Compound`/`Member`:
    - **Classes, structs, uniões e namespaces** viram `Compound`: `refid` = USR, `name` = `qualified`, `detail` = o `doc` sem o `brief` do começo, `bases` = os `to_name` das relações `base`, `derived` = os `qualified` de quem tem `base` para o USR, `inner` = as classes com `parent_usr` igual ao USR.
    - **Um `Compound` `file` por arquivo:** `name` é o basename; os membros são as funções, variáveis, enums e aliases de escopo de namespace; `inner` são as classes do arquivo.
    - **A `section` de cada `Member`:**
      - um método vira `{public,protected,private}-func`, ou `public-static-func` quando é estático;
      - um campo vira `{…}-attrib`, ou `public-static-attrib`;
      - um enum ou alias dentro de uma classe vira `public-type`;
      - um método que o `qt_member` dá como `signal` vira `signal`, e um `slot` vira `public-slot`;
      - uma linha `qt_member` de propriedade vira um `Member` com `kind="property"`, `section="property"` e `signature` `<type> <name>` mais ` READ x WRITE y NOTIFY z` só com o que existe.
  - `docmcp.codeindex`:
    - `DB` é `ROOT/".cache"/"codeindex"/"index.db"`;
    - `binary() -> Path | None`: `codeindex/build-termux/codeindex` quando `repo.on_phone()`, senão `codeindex/build/codeindex`, quando existe;
    - `why_stale() -> str | None`: `None` quando o banco é mais novo que todo arquivo de `repo.tracked("src/*")`;
    - `dirty_count() -> int`: quantos arquivos de `src/` são mais novos que o banco, contando 1000 quando um header incluído por quase tudo (`appbase.h`, `qtobj.h` e os do PCH) mudou;
    - `ensure() -> str | None`: roda o binário (`native <bin> index` no celular, por `repo.run`, timeout 900 s) quando está velho e devolve o motivo; levanta `DocError` com a mensagem dele quando falha. **Ele nunca indexa sozinho** sem banco (o primeiro índice é à mão, `codeindex index`), com mais de 20 arquivos sujos, ou com um build local rodando (um `logs/buildApk-*.log` sem `Done in`/`interrupted`/`failed` e modificado nos últimos 10 min). Nesses casos levanta `codeindex.Skipped(motivo)`, e o servidor responde pelo banco velho e diz por quê.

- [ ] **Passo 1: o esquema compartilhado.** `docmcp/tests/fixtures/index.sql` começa com o DDL exato que o `openSqlite` cria (copie do `sqlite3 <db> .schema` de um banco recém-criado) e segue com as linhas da mesma "lâmpada" da Tarefa 4: `Lamp`, `DeskLamp`, os dois `glow`, `level_`, uma propriedade `level` e um sinal `levelChanged`.
- [ ] **Passo 2: o teste de deriva**, em `codeindex/tests/test_index.py`: `test_schema_matches_docmcp_fixture`. O DDL de `sqlite_master` (sem a ordem e o espaço em branco) de um banco recém-criado é igual ao do começo de `docmcp/tests/fixtures/index.sql`.
- [ ] **Passo 3: os testes que falham** (`test_sqlindex.py`, com o banco feito pelo `sqlite3.executescript(index.sql)` numa pasta temporária):
  - `test_find_class_and_members`: `find("Lamp")[0]` tem `bases == ["QObject"]` e `derived == ["DeskLamp"]`; os membros agrupados pelo `model.SECTIONS` dão `properties`, `signals` e `methods`, e `glow` aparece duas vezes, com as duas assinaturas;
  - `test_file_compound`: `file("src/lamp.h").inner == ["Lamp"]`;
  - `test_tree_like_doxygen`: `tree("Lamp", 2)` tem a mesma forma do teste equivalente em `test_model.py`.
- [ ] **Passo 4: ver falhar** (`python3 -m unittest discover -s docmcp/tests -t .`).
- [ ] **Passo 5: implementar** `model.Index.of`, `sqlindex.load` e `codeindex.py`.
- [ ] **Passo 6: ver passar**, e confirmar que os testes antigos do `docmcp` continuam passando.
- [ ] **Passo 7: commit** `docmcp: the code index's database as a model.Index`.

### Tarefa 9: o servidor no banco, com a reserva no Doxygen

**Arquivos:**
- Modificar: `docmcp/server.py` (`load()`, `index()`, `doc_status`, as `INSTRUCTIONS`)
- Teste: `docmcp/tests/test_backend.py`, e `docmcp/tests/smoke.py`

**Interfaces:**
- Consome: `sqlindex.load`, `codeindex.ensure`/`why_stale`/`binary`/`DB` (T8), `buildmcp.phone.state()` (o celular está quente quando algum item de `problems` contém `"hot"`).
- Produz: `server.choose_backend() -> tuple[str, str]`, que devolve `(backend, por quê)`; o `backend` é `"codeindex"` ou `"doxygen"`. As regras, em ordem:
  1. `DOCMCP_BACKEND=doxygen` no ambiente força o Doxygen;
  2. sem binário e sem banco, vai o Doxygen (`"codeindex not built"`);
  3. banco velho e celular quente, ou `ensure()` levantou `Skipped`: o banco velho, com o motivo (`"stale: phone hot, not indexing"`, `"stale: 290 files dirty, run codeindex index"`, `"stale: a build is running"`);
  4. banco velho: `ensure()`, e se ele falhar, o banco velho (se houver) ou o Doxygen, com a mensagem;
  5. senão, o `"codeindex"`.

  O `doc_lint` continua no Doxygen (`load_doxygen()` separado), porque a verificação `doxygen` é do Doxygen. O `doc_status` ganha `backend` e `backend_reason`.

- [ ] **Passo 1: os testes que falham** (`test_backend.py`, trocando `codeindex.binary`, `codeindex.DB`, `codeindex.why_stale`, `codeindex.ensure` e `phone.state` por funções de teste com `unittest.mock.patch`):
  - `test_forced_doxygen`;
  - `test_no_binary_no_db_is_doxygen`;
  - `test_hot_phone_keeps_old_db` (o `ensure` não é chamado);
  - `test_failed_index_falls_back_to_old_db` (`backend == "codeindex"`, e a razão contém a mensagem do erro);
  - `test_fresh_db`;
  - `test_many_dirty_skips` e `test_build_running_skips` (o `ensure` real com `repo.run` trocado: ele nunca é chamado).
- [ ] **Passo 2: ver falhar; implementar; ver passar** (`python3 -m unittest discover -s docmcp/tests -t .`).
- [ ] **Passo 3: o smoke de verdade.** `uv run --script docmcp/tests/smoke.py`, com o banco da Tarefa 7 em `.cache/codeindex/`: o `doc_status` diz `backend: codeindex`, e `doc_symbol DrawText` dá as mesmas bases e os mesmos grupos de membros que dava pelo Doxygen. Compare as duas saídas com `DOCMCP_BACKEND=doxygen` e anote as diferenças no README (o esperado: o banco tem mais, por exemplo as sobrecargas separadas).
- [ ] **Passo 4: commit** `docmcp: answer from the code index, Doxygen when it can't`.

### Tarefa 10: busca pelo FTS5, `doc_callers` e `doc_map`

**Arquivos:**
- Modificar: `docmcp/sqlindex.py`, `docmcp/server.py`
- Teste: `docmcp/tests/test_sqlindex.py`

**Interfaces:**
- Produz:
  - `SqlIndex.scored(query, kind)`: primeiro os acertos de nome (as pontuações do `model.score`), depois os do FTS5 sobre `brief` e `doc` (`ORDER BY bm25(symbol_fts)`), sempre abaixo de todo acerto de nome, sem repetir um nome;
  - `SqlIndex.callers(name: str, depth: int, direction: str) -> list[dict[str, object]]`:
    - o `name` é qualificado ou curto, e todas as sobrecargas entram, cada uma com `signature`;
    - o `direction` é `"callers"` ou `"callees"`;
    - o `depth` vai de 1 a 3;
    - cada nó é `{name, signature, at, via}`, em que `via` é o `arquivo:linha` da chamada, com os filhos em `callers` ou em `callees`;
    - sem repetir um USR num caminho, e no máximo 60 nós (`"truncated": true` quando cortou);
    - uma chamada para um USR que não está mais em `symbol` aparece com o `to_name` e `at` vazio;
  - `SqlIndex.map(diagram: Path) -> dict[str, object]`, com `start`, `areas`, `totals` e `next`:
    - `start`: a definição de `main` e quantos tipos têm `qml_name`;
    - `areas`: uma por `##` do `docs/class-diagram.md` que tenha um bloco Mermaid, com o título e as classes do bloco (os dois lados das linhas `<|--` que existem no banco), mais uma área `src/reduce (vreduce)` com as classes de `vreduce::`. Cada área mostra no máximo 6 classes, as que mais recebem relações (`base`, `calls` para os métodos delas e `override`), cada uma com `{name, brief, at}` e o `brief` cortado em 100 caracteres;
    - `totals`: classes, funções, chamadas e sem documentação;
    - `next`: três linhas fixas: `"doc_symbol <Class> for one class"`, `"doc_callers <function> for who calls it"`, `"doc_search <words> before grep"`;
  - as ferramentas `doc_callers(name, depth=1, direction="callers")` e `doc_map()`, as duas com `READ`. Com o backend Doxygen, elas levantam `ToolError("needs the code index; doc_status says why it isn't in use")`.

- [ ] **Passo 1: os testes que falham.** O `index.sql` ganha um `Room::light()` que chama `Lamp::glow(int)` e um `House::open()` que chama `Room::light()`.
  - `test_search_doc_word_after_names`: uma palavra que só existe num `doc` acha o símbolo, e um acerto de nome vem antes;
  - `test_callers_depth`: `callers("Lamp::glow", 2, "callers")` tem `Room::light` com `House::open` dentro, e o `via` de cada um;
  - `test_callers_overloads`: `callers("glow", 1, "callees")` traz as duas sobrecargas, cada uma com a sua assinatura;
  - `test_callers_cycle`: um `a` que chama `b`, que chama `a`, com `depth` 3, termina sem repetir;
  - `test_callers_removed_target`: uma linha `calls` cujo `to_usr` não está em `symbol` aparece pelo `to_name`;
  - `test_map_shape`: usa um `class-diagram.md` de fixture com duas áreas. Cada área tem até 6 classes, cada `brief` tem até 100 caracteres, `next` tem 3 linhas, e o `json.dumps` do mapa tem menos de 12000 caracteres.
- [ ] **Passo 2: ver falhar; implementar; ver passar.**
- [ ] **Passo 3: o smoke de verdade**, com `doc_map` e `doc_callers PlayerSession::playFrom` no código real. Confira o tamanho do mapa real (abaixo de 12000 caracteres; se passar, reduza para 5 classes por área) e anote no README.
- [ ] **Passo 4: commit** `docmcp: doc_map and doc_callers, the search by FTS5`.

### Tarefa 11: `codeindex docs`, os trechos gerados

**Arquivos:**
- Criar: `codeindex/src/docs.h`, `codeindex/src/docs.cpp`
- Modificar: `codeindex/src/main.cpp`, `docs/class-diagram.md`, `docs/file-index.md`
- Teste: `codeindex/tests/test_docs.cpp`

**Interfaces:**
- Consome: `Store` (T2), aberto só para leitura, pelas mesmas tabelas.
- Produz:
  - `struct DocsReport {std::vector<std::string> changed, problems;}`;
  - `std::string rewriteInheritance(std::string_view block, std::string_view adopt, const ClassGraph&, std::vector<std::string>& problems)`;
  - `std::string rewriteFiles(std::string_view doc, const std::vector<std::string>& gitFiles, const std::map<std::string, std::string>& briefs, std::vector<std::string>& problems)`;
  - `struct ClassGraph {std::map<std::string, std::vector<std::string>> bases;}`, que vai do nome curto da classe às bases diretas, curtas, na ordem da declaração (só as classes de `src/`; um nome curto repetido usa o qualificado);
  - o subcomando `codeindex docs [--root .] [--db …] [--check]`. Ele imprime o `DocsReport` em JSON e sai com 1 quando `--check` acha um trecho velho ou um problema.

**As regras de reescrita** (decididas aqui):
- **O `class-diagram.md`.**
  - **O marcador:** `<!-- codeindex:inheritance adopt=A,B -->` na linha antes de cada ` ```mermaid ` de herança, e `<!-- codeindex:end -->` na linha depois do ` ``` `.
  - **Dentro do bloco**, só as linhas `X <|-- Y` cujo `Y` é uma classe do `ClassGraph` são do gerador. As outras linhas ficam como estão, na posição delas: `direction`, `class … { }`, as setas de uso `-->`, e as linhas `<|--` de apelidos como `Writer_logfile`.
  - **Uma linha `X <|-- Y` do gerador** que não é mais verdade é apagada, e o fato vai para `changed`.
  - **Uma aresta nova** entra depois da última linha `<|--` do bloco, ordenada por nome. Ela é nova quando a base é uma classe já presente no bloco e uma base direta ainda não tem linha, ou quando a base está em `adopt` e o derivado não está no bloco.
  - **`--check`:** uma classe de `src/` que não aparece em bloco nenhum vira um `problems` (`class X is in no diagram block`).
  - **Um marcador sem `end`** é erro (`problems`), e o arquivo não é tocado.
- **O `file-index.md`.**
  - **O marcador:** `<!-- codeindex:files <prefixo> -->` … `<!-- codeindex:end -->` em volta da lista `- \`…\`` de cada `##`. Com o prefixo `.`, só entram os arquivos da raiz, sem `/`.
  - **A lista:** os `git ls-files` com o prefixo, menos os que um marcador de prefixo mais longo reivindica, em ordem de caminho.
  - **Cada linha:** um `.h`/`.hpp` que tem `brief` no banco (o do primeiro tipo do arquivo, ou o do arquivo) vira ``- `src/x.h`: <brief>``; os outros ficam ``- `x` ``.
  - **`--check`:** um arquivo que nenhum marcador reivindica vira um `problems`.
  - **Sem banco:** o `docs` roda do mesmo jeito, só sem os resumos.

- [ ] **Passo 1: os testes que falham** (as strings de entrada são escritas no próprio teste).
  - `TEST_CASE("wrong edge removed, others kept")`: o bloco tem `QtObj <|-- Draw`, `Draw <|-- DrawText`, `Draw --> Render : uses` e `AppBase <|-- Writer_logfile`, e o grafo diz que `DrawText` herda de `Draw` e `TextValues`. A saída mantém a seta de uso e o apelido, mantém `Draw <|-- DrawText` e acrescenta `TextValues <|-- DrawText`.
  - `TEST_CASE("adopt pulls new children")`: com `adopt=QtObj` e uma classe nova `Lamp : QtObj` no grafo, entra `QtObj <|-- Lamp`. Sem `adopt`, ela não entra.
  - `TEST_CASE("unterminated marker leaves the file")`: o problema é anotado, e a saída é igual à entrada.
  - `TEST_CASE("file lists with briefs and longer prefixes")`: os marcadores `src/` e `src/reduce/`; o `src/reduce/a.hpp` só aparece no segundo, e `src/x.h` sai com o brief.
  - `TEST_CASE("unclaimed file is a problem")`.
- [ ] **Passo 2: ver falhar; implementar; ver passar** (`ctest --preset termux -R docs`).
- [ ] **Passo 3: os marcadores nos documentos de verdade.**
  - **No `class-diagram.md`:** em volta de cada um dos oito blocos. O `adopt` do primeiro (as raízes) é `QtObj,AppBase`; nos outros, as bases de `src/` do lado esquerdo das linhas `<|--` do bloco, menos `QtObj` e `AppBase`.
  - **No `file-index.md`:** em volta da lista de cada `##`.
  - **Depois:** rode `codeindex docs` e leia o diff inteiro (`git diff docs/`). Só listas e linhas `<|--` podem mudar, e cada aresta mudada é conferida no header antes do commit. Então `codeindex docs --check` sai com 0.
  - **O cabeçalho do `file-index.md`:** "Regenerate after adding or removing files" vira "`codeindex docs` regenerates the lists (`codeindex/README.md`)".
- [ ] **Passo 4: commit** `codeindex docs: the diagram's inheritance and the file index's lists come from the index`.

### Tarefa 12: as tabelas legíveis (pandas) e a documentação

**Arquivos:**
- Criar: `codeindex/report.py`, `codeindex/tests/test_report.py`, `codeindex/README.md`, `codeindex/CLAUDE.md` (curto: os comandos, as regras do multithread, onde está o design)
- Modificar: `CLAUDE.md` (uma seção curta "O índice do código", e a linha "comece pelo `doc_map`; para achar algo, `doc_search` antes de `grep`" em "Claude Code no repositório"), `docs/AGENTS-QUICKSTART.md` (a mesma linha, no começo), `docmcp/README.md` (o backend, `doc_callers` e `doc_map`), `docs/file-index.md` (os arquivos novos, pelo `codeindex docs`), `TODO.md` (o job na nuvem e o `--check` no `-C`, como pendentes)
- Teste: `codeindex/tests/test_report.py`

**Interfaces:**
- Consome: o banco (o esquema da Tarefa 2; a fixture `docmcp/tests/fixtures/index.sql`).
- Produz: `uv run --script codeindex/report.py [--db .cache/codeindex/index.db] [--out .cache/codeindex/relatorio.xlsx] [--md]`.
  - **O cabeçalho PEP 723:** `pandas>=3.1`, `xlsxwriter>=3.3`, `tabulate>=0.9`.
  - **As cinco abas**, lidas com `pd.read_sql`, com os nomes em pt-BR:
    - `Símbolos`: qualified, kind, signature, file, line, brief;
    - `Classes`: classe, arquivo, membros, sem documentação, bases;
    - `Por pasta`: pasta, classes, funções, % sem documentação;
    - `Mais chamadas`: as 50 funções com mais chamadores, com o número;
    - `Qt`: dono, nome QML, kind, nome, tipo, read, write, notify.
  - **O formato:** colunas com largura ajustada ao conteúdo, cabeçalho congelado e autofiltro.
  - **`--md`:** imprime as mesmas tabelas em Markdown, as 20 primeiras linhas de cada.

- [ ] **Passo 1: os testes que falham** (`test_report.py`, rodados por `uv run --with pandas --with xlsxwriter --with tabulate python -m unittest codeindex/tests/test_report.py`, sobre o banco da fixture):
  - `test_xlsx_has_five_sheets`: o `.xlsx` é um zip com `xl/worksheets/sheet1.xml` a `sheet5.xml`, e o `xl/workbook.xml` contém `Símbolos` e `Mais chamadas`;
  - `test_md_tables`: o stdout do `--md` contém `| qualified` e `Lamp::glow`;
  - `test_most_called`: na fixture da Tarefa 10, `Lamp::glow(int)` vem em primeiro.
- [ ] **Passo 2: ver falhar; implementar; ver passar.**
- [ ] **Passo 3: a documentação.**
  - **O `codeindex/README.md`:** os comandos dos dois presets, os números medidos na Tarefa 7 e as diferenças do smoke na Tarefa 9.
  - **O `CLAUDE.md`:** as linhas da lista acima, e ele continua abaixo de 40 mil caracteres (`wc -c CLAUDE.md`).
  - **Os trechos gerados:** `codeindex docs` e depois `codeindex docs --check` sai com 0.
- [ ] **Passo 4: as verificações finais.**
  - **O formato:** `git ls-files -co --exclude-standard 'codeindex/*.cpp' 'codeindex/*.h' | xargs clang-format --dry-run --Werror` não imprime nada.
  - **O clangd:** `clangd --check=<f> --check-locations=false` limpo em cada `.cpp`.
  - **Os testes:** `ctest --preset termux` passa todos, `python3 -m unittest discover -s docmcp/tests -t .` passa, e o `uv run --script docmcp/tests/smoke.py` também.
  - **O lint:** `mcp__owlview-docs__doc_lint` sobre `codeindex/src` não dá achado `html`, `first-sentence` nem `line-comment`.
- [ ] **Passo 5: commit** `codeindex: the pandas report, the README, and the CLAUDE.md's word to start from doc_map`.
