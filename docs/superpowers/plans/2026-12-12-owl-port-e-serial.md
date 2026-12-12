# O port `owl` e o `owl::serial`: plano de construção

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** O OwlView passa ao port `owl` (os nomes novos do owl-stl), o owl-stl ganha o `owl::serial` (MessagePack sobre o reflect-cpp), e as listas do app passam a ser gravadas em binário por ele, com a migração única dos `.json`.

**Architecture:** O owl-stl ganha um alvo só de headers, `owl::serial`, ligado pela feature `serial` do vcpkg. O app troca o port `owl-stl` pelo `owl` (o mesmo do maestro), e o `StateFile` passa a gravar pelo `owl::serial::writeFile`. Dois modelos (`readState`/`writeState`) leem o `.bin` ou, na primeira vez, o `.json` antigo.

**Tech Stack:** C++23, reflect-cpp 0.26 (`rfl::msgpack`, `rfl::json`), vcpkg (overlay ports), Qt 6.12 (o app e os testes, Qt Test), CMake.

**Spec:** `docs/superpowers/specs/2026-12-12-owl-metadados-e-serializacao-design.md` (as partes 1 e 2). A parte 3 (o `files.bin`) e as seguintes ganham planos próprios.

## Global Constraints

- O owl-stl não inclui nada do Qt. C++23, compila com a libc++ 21 e a libstdc++ 14; nada de `std::chrono::parse`.
- O formato gravado é o MessagePack (`rfl::msgpack`), lido com `rfl::DefaultIfMissing`. O JSON só sai pelo `toText`.
- Toda gravação é atômica: temporário na mesma pasta, `fsync`, `rename`. Nada é gravado na thread da GUI.
- Um `.json` antigo nunca é apagado nem reescrito.
- O port `owl` pede `ffmpeg[avcodec,avformat]`, `exiv2[xmp]` e `taglib` sem as features padrão (outra feature recompilaria o FFmpeg), e `reflectcpp[msgpack]` na feature `serial`.
- Uma mudança no owl-stl chega ao app só com o `REF`, o `SHA512` (`curl -sL https://github.com/JoaoRoch4/owl-stl/archive/<REF>.tar.gz | sha512sum`) e a mesma versão no `vcpkg.json` do port, a do `project()` e a do `vcpkg.json` do owl-stl.
- O owl-stl trabalha no branch `ccr-fa2da33a-q869o9` (o `REF` aponta um commit dele); o OwlView no mesmo nome de branch, por PR.
- Todo commit que muda o app sobe o patch do `VERSION` (hoje `0.1.1-beta`).
- Os testes rodam na nuvem (`Tests`, `X11`, `Build APK`); um teste novo do app é Qt Test.
- Código e comentários em inglês, Javadoc; commits em português, com as linhas de atribuição da sessão.

## Review Focus

1. **Um `.json` de lista com um campo que a struct não tem mais, ou sem um que ela ganhou:** lido como antes (o `DefaultIfMissing` e a tolerância a campos a mais do `rfl::json`), sem `.bad`. Teste: `tst_statefile::legacyJsonWithExtraAndMissingFields` (Tarefa 3).
2. **O app morto entre o `write` do temporário e o `rename`:** o arquivo antigo continua inteiro e o temporário não é lido como estado. Teste: `tst_owlserial::leftoverTempIsIgnored` (Tarefa 2).
3. **O `.bin` existe e está estragado, e o `.json` antigo também existe:** o `.bin` vai para `.bin.bad` e o app começa vazio. Não volta ao `.json`, que estaria velho. Teste: `tst_statefile::badBinDoesNotFallBackToJson` (Tarefa 3).
4. **As chaves e cookies dos boards (`setPrivate`) continuam com permissão 600 depois da troca.** Teste: `tst_owlserial::ownerOnlyFileIs0600` e `tst_statefile::privateStaysOwnerOnly`.
5. **Uma data antes de 1970 ou o `time_point` máximo:** ida e volta sem estouro. Teste: `tst_owlserial::timePointsRoundTrip`.

---

### Task 1: O OwlView no port `owl`

Só nomes: nenhum comportamento muda.

**Files:**
- Create: `ports/owl/portfile.cmake`, `ports/owl/vcpkg.json` (cópia do `ports/owl` do maestro-build, com a versão `0.5.1`, o `REF 52183216f29bcc5006e6a28c1d0ced573009dbcf` e o `SHA512 5a00cc7e2d36cb3dd85f327f3546255cc17d835b60c6e4cdb4e337bf35ee5e152a01f1723335dde564e0c3d0e000b9cd217a28a686c02b89bb17a75de5237498`)
- Delete: `ports/owl-stl/`
- Rename: `cmake/owlstl.cmake` → `cmake/owl.cmake` (a função `owl_add_owl()`, `find_package(owl CONFIG REQUIRED)`, o alvo `owl::fileinfo`, as macros `OWL_FFMPEG`, `OWL_TAGLIB`, `OWL_EXIV2`)
- Modify: `vcpkg.json`, `tests/vcpkg.json` (a dependência `owl` com a feature `fileinfo`), `CMakeLists.txt`, `tests/CMakeLists.txt` (`owl::owl`, `owl::fileinfo`, `include(…/owl.cmake)`), `CMakePresets.json` (o `VCPKG_OVERLAY_PORTS` que hoje é `ports/owl-stl` passa a `ports/owl`), `tests/CMakePresets.json` (o mesmo), `.github/workflows/tests.yml` e `x11.yml` (o filtro `ports/owl-stl/**` → `ports/owl/**`), `.github/apt/tests.txt` e `tests/data/media/make.sh` (comentários)
- Modify (C++): todo `#include <stl/…>` → `<owl/…>`, todo `stl::` da biblioteca → `owl::`, todo `OWL_STL_*` → `OWL_*`, nos 7 arquivos de `src/` e nos 11 de `tests/` que o `grep -rln "stl::\|OWL_STL_\|<stl/" src tests` lista
- Modify (docs): `CLAUDE.md`, `src/CLAUDE.md`, `tests/CLAUDE.md` e `ports/CLAUDE.md` onde citam o `owl-stl::`/`ports/owl-stl`/`cmake/owlstl.cmake`; `docs/file-index.md` regenerado
- Modify: `VERSION` → `0.1.2-beta`

**Interfaces:**
- Produces: o pacote `owl` com os alvos `owl::owl` e `owl::fileinfo`; o C++ do app usa `owl::fileinfo::…`, `owl::HDelegate`, `owl::HTalk`; `cmake/owl.cmake` com `owl_add_owl()`, que as Tarefas 2 e 3 estendem.

- [ ] **Step 1: Os arquivos do port e do CMake, como na lista acima.** Dentro de um namespace do app (`owl::media::info`), a biblioteca é escrita `owl::fileinfo::…` (a regra do `src/CLAUDE.md`: outra categoria começa por `owl::`).
- [ ] **Step 2: Nada sobrou do nome antigo.** Run: `grep -rn "owl-stl::\|OWL_STL_\|<stl/\|ports/owl-stl\|owlstl.cmake\|\bstl::" --include=* -I . | grep -v "^./build\|^./docs/superpowers\|^./done.md\|^./.git/"`. Expected: nenhuma linha.
- [ ] **Step 3: O formato.** Run: `clang-format --dry-run -Werror` nos `.cpp`/`.h` mudados. Expected: nenhuma saída.
- [ ] **Step 4: Commit e push.** `git commit -m "O port owl no lugar do owl-stl: os nomes novos do pacote (0.1.2-beta)"` e push no branch.
- [ ] **Step 5: A nuvem.** O push dispara o `Tests` e o `X11`; dispare o `Build APK` release no branch (`gh workflow run build-apk.yml --ref ccr-fa2da33a-q869o9`). Expected: os três verdes; no log do Build APK, só o port `owl` compilado no vcpkg (o FFmpeg, a Exiv2 e a TagLib restaurados do cache, `Restored N package(s)`).

### Task 2: `owl::serial` no owl-stl

**Files (owl-stl, `/home/user/owl-stl`):**
- Create: `include/owl/serial/serial.h` (a API), `include/owl/serial/chrono.h` (o `rfl::Reflector` do `time_point`), `src/serial/headers.cpp` (compila os headers sozinhos, com as flags de aviso do `owl-log-headers`, só quando é o projeto de cima)
- Modify: `CMakeLists.txt` (a opção `OWL_SERIAL`, o alvo `owl-serial` INTERFACE com `EXPORT_NAME serial`, `find_package(reflectcpp CONFIG REQUIRED)`, linka `reflectcpp::reflectcpp`; o install dos headers de `serial/` só com ele, como o `term`), `cmake/owl-config.cmake.in` (`find_dependency(reflectcpp)` com o `OWL_SERIAL`), `vcpkg.json` (a feature `serial` → `reflectcpp` com `msgpack`, sem as features padrão), `project(owl VERSION 0.6.0)` e `vcpkg.json` `0.6.0`, `CLAUDE.md` (o alvo novo)

**Files (OwlView):**
- Modify: `ports/owl/portfile.cmake` (o `REF` do commit novo, o `SHA512`, `serial OWL_SERIAL` no `vcpkg_check_features`, `OWL_SERIAL` nos `MAYBE_UNUSED_VARIABLES`), `ports/owl/vcpkg.json` (`0.6.0`, a feature `serial`), `tests/vcpkg.json` (a feature `serial` do `owl`), `cmake/owl.cmake` (para o configure se faltar o alvo `owl::serial`), `tests/CMakeLists.txt`
- Test: `tests/tst_owlserial.cpp`

**Interfaces:**
- Produces (`#include "owl/serial/serial.h"`, namespace `owl::serial`):
  - `enum class ErrorKind { kMissing, kUnreadable, kNoSpace, kNoPermission, kOther };`
  - `struct Error { ErrorKind kind; std::string message; };`
  - `enum class Access { kShared, kOwnerOnly };`
  - `template <class T> [[nodiscard]] std::vector<std::byte> toBytes(const T& value);`
  - `template <class T> [[nodiscard]] std::expected<T, Error> fromBytes(std::span<const std::byte> bytes);` (com `rfl::DefaultIfMissing`)
  - `template <class T> [[nodiscard]] std::string toText(const T& value);` (JSON, `rfl::json::write`)
  - `[[nodiscard]] inline std::expected<void, Error> writeFile(const std::filesystem::path& path, std::span<const std::byte> bytes, Access access = Access::kShared);`
  - `template <class T> [[nodiscard]] std::expected<void, Error> save(const std::filesystem::path& path, const T& value, Access access = Access::kShared);`
  - `template <class T> [[nodiscard]] std::expected<T, Error> load(const std::filesystem::path& path);` (ilegível: o arquivo vira `<path>.bad`, substituindo um `.bad` anterior, e volta `kUnreadable`)
  - `inline constexpr std::string_view kTempSuffix = ".owl-tmp";`
- Produces (`owl/serial/chrono.h`): `rfl::Reflector<std::chrono::system_clock::time_point>` com `ReflType = std::int64_t` (milissegundos desde 1970, `duration_cast` truncando; o `time_point::max()` volta como o maior milissegundo representável).

- [ ] **Step 1: O teste, que falha** (`tests/tst_owlserial.cpp`, Qt Test, numa `QTemporaryDir`). Uma struct `V1 { std::string name; std::optional<int> count; std::vector<std::string> tags; std::chrono::system_clock::time_point when; }` e `V2` igual com `std::string added`:

```cpp
void roundTrip();          // fromBytes<V1>(toBytes(v)) == v, campo a campo
void missingFieldDefaults(); // fromBytes<V2>(toBytes(V1{…})) tem added == "" e o resto igual
void notMessagePack();     // fromBytes<V1>(bytes de "hello") → kind == kUnreadable
void saveThenLoad();       // save(p, v) e load<V1>(p) == v; nenhum arquivo com kTempSuffix na pasta
void saveReplaces();       // save duas vezes: load devolve a segunda
void loadMissing();        // load<V1>(pasta/"nada.bin") → kMissing, nada criado
void loadUnreadable();     // um arquivo com "x": load → kUnreadable; o arquivo sumiu; "<p>.bad" tem "x"
void leftoverTempIsIgnored(); // p e p+kTempSuffix com lixo: load<V1>(p) devolve o p; save(p) funciona
void ownerOnlyFileIs0600(); // save(p, v, Access::kOwnerOnly): permissões == owner_read|owner_write
void parentMissing();      // save(pasta/"não"/"x.bin") → erro, nada criado
void textIsJson();         // toText(v) contém "\"name\":" e o nome
void timePointsRoundTrip(); // 1969-12-31T23:59:59.999 (negativo), a época, agora (truncado ao ms), time_point::max()
```

- [ ] **Step 2: Falha.** Sem o owl-stl novo, o `tests/` não compila (`owl/serial/serial.h` não existe). Expected: FAIL na compilação.
- [ ] **Step 3: Os headers** no owl-stl. O `writeFile` cria `<path><kTempSuffix>` com `open(O_WRONLY|O_CREAT|O_TRUNC|O_CLOEXEC, 0600 ou 0644)`, escreve tudo (laço sobre gravações curtas), `fsync`, `close`, `rename` por cima e `fsync` na pasta; numa falha apaga o temporário. O `errno` vira o `ErrorKind` (`ENOENT` → `kMissing`, `ENOSPC` → `kNoSpace`, `EACCES`/`EPERM` → `kNoPermission`). O `toBytes` usa `rfl::msgpack::write` e copia para `std::byte`; o `fromBytes` usa `rfl::msgpack::read<T, rfl::DefaultIfMissing>` sobre os bytes vistos como `char` por `std::bit_cast` de ponteiro (nenhum `reinterpret_cast`).
- [ ] **Step 4: Compila no container.** Os headers sozinhos: `cmake -S /home/user/owl-stl -B /tmp/…/owl-build -G Ninja -DOWL_SERIAL=ON -DCMAKE_TOOLCHAIN_FILE=/opt/vcpkg/scripts/buildsystems/vcpkg.cmake -DVCPKG_MANIFEST_FEATURES=serial && cmake --build /tmp/…/owl-build`. Expected: o `src/serial/headers.cpp` compila sem aviso.
- [ ] **Step 5: Commit e push no owl-stl** (`ccr-fa2da33a-q869o9`): "owl::serial: MessagePack sobre o reflect-cpp, com a gravação atômica (0.6.0)".
- [ ] **Step 6: O port do app** no commit novo (o `REF`, o `SHA512`, a versão, a feature `serial`), o `tests/vcpkg.json` e o `tests/CMakeLists.txt` (`add_qt_test(owlserial)`, linka `owl::serial`). O app em si não muda: sem subir o `VERSION`.
- [ ] **Step 7: A nuvem.** Push no OwlView. Expected: `Tests` verde, com `tst_owlserial` passando; o vcpkg compila só o `owl` e o que a feature `serial` pede e o cache não tem.

### Task 3: As listas do app em binário

**Files:**
- Create: `src/core/statecodec.h` (os modelos `readState` e `writeState`)
- Modify: `src/core/statefile.h`, `src/core/statefile.cpp` (o `.bin`, o `.json` antigo, o `owl::serial::writeFile`), `CMakeLists.txt` e `vcpkg.json` (o app linka `owl::serial`; a feature `serial` do `owl`), `cmake/owl.cmake`
- Modify (os donos): `src/jobs/reducemanager.cpp`, `src/jobs/downloadmanager.cpp`, `src/library/playlist/playlistlibrary.cpp`, `src/library/search/tagbrowser.cpp`, `src/library/search/savedsearches.cpp`, `src/library/home/positionbook.cpp`, `src/library/historylist.cpp`, `src/library/onlinelist.cpp`, `src/library/medialists.cpp`, `src/media/thumbs/thumbservice.cpp`, `src/storage/viewtops.cpp`, `src/connection/gallery/boardlogins.cpp`, `src/connection/link/linkkinds.cpp`; e o `src/library/database/tagcache.cpp`, que grava sozinho, passa a `owl::serial::save`/`load` com `tags.bin`
- Test: `tests/tst_statefile.cpp` (novo), e os testes que leem um arquivo que o app gravou (`tst_playlistlibrary`, `tst_positionbook`, `tst_medialists`, `tst_boardlogins`, `tst_linkkinds`, `tst_tagbrowser`, `tst_tagcache`…): passam a ler o `.bin` por `owl::serial::load`. Fixtures gravados como `.json` ficam: eles exercitam a migração.
- Modify: `VERSION` → `0.1.3-beta`; `src/CLAUDE.md` (a persistência: MessagePack pelo owl, o `.json` lido uma vez)

**Interfaces:**
- Consumes: `owl::serial::toBytes`, `fromBytes`, `writeFile`, `Access` (Tarefa 2).
- `StateFile` (o construtor continua recebendo `"history.json"`, o nome de antes): grava em `history.bin`, ao lado.
  - `bool exists() const;` → o `.bin` ou o `.json`
  - `QByteArray load() const;` → os bytes do `.bin` se ele existe, senão os do `.json`
  - `bool legacy() const;` → verdadeiro quando o `load()` vem do `.json`
  - `void setAside();` → o `.bin` vira `.bin.bad`; um `.json` antigo nunca é movido
  - `using Serializer = std::function<QByteArray()>;` e o resto, como estão
- Produces (`src/core/statecodec.h`, namespace `owl::core`):
  - `template <class T> std::optional<T> readState(StateFile& file);` → `std::nullopt` sem arquivo; com o `.bin`, `owl::serial::fromBytes<T>`; com o `.json`, `rfl::json::read<T, rfl::DefaultIfMissing>`; ilegível: `file.setAside()` e `std::nullopt`
  - `template <class T> StateFile::Serializer writeState(T state);` → o serializer que devolve `owl::serial::toBytes(state)` como `QByteArray`

- [ ] **Step 1: O teste, que falha** (`tests/tst_statefile.cpp`, `QStandardPaths::setTestModeEnabled(true)`), com uma struct `Saved { std::string name; std::vector<int> rows; }`:

```cpp
void writesBinBesideJson();      // StateFile("x.json") + writeState + flushAndWait: x.bin existe; fromBytes<Saved> dele == o estado; nenhum x.json criado
void legacyJsonReadOnce();       // só x.json com {"name":"a","rows":[1]}: exists(), legacy(), readState == {"a",{1}}; depois de gravar: x.bin existe, x.json intacto (mesmos bytes), legacy() falso num StateFile novo
void binWinsOverJson();          // x.bin com {"b"} e x.json com {"a"}: readState devolve "b"
void badBinDoesNotFallBackToJson(); // x.bin com lixo e x.json válido: readState == nullopt; x.bin.bad existe; x.json intacto
void legacyJsonWithExtraAndMissingFields(); // x.json com {"name":"a","old":true}: readState == {"a",{}}, sem .bad
void privateStaysOwnerOnly();    // setPrivate(true) + gravar: x.bin com permissões 0600
```

- [ ] **Step 2: Falha.** `statecodec.h` não existe. Expected: FAIL na compilação.
- [ ] **Step 3: O `StateFile` e o `statecodec.h`.** O `write()` troca o `QSaveFile` pelo `owl::serial::writeFile(path, std::as_bytes(span), private_ ? Access::kOwnerOnly : Access::kShared)`, na thread dele, como hoje; o erro vai para o log com o caminho.
- [ ] **Step 4: Passa** (`ctest -R statefile`, na nuvem).
- [ ] **Step 5: Os donos.** Em cada um: o `rfl::json::read<…>(state_.load()…)` com o `setAside()` vira `if (auto read = owl::core::readState<Saved…>(state_))`, e o `QByteArray::fromStdString(rfl::json::write(state))` vira `owl::core::writeState(std::move(state))`. O JSON que vem da rede (`tagapi`, `gallerydl`, `linkresolver`, `posttags`) não muda. O `tagcache.cpp` grava o `tags.bin` por `owl::serial::save` na thread do banco e o lê por `owl::serial::load`, caindo no `tags.json` antigo pelo `rfl::json` só quando o `.bin` não existe.
- [ ] **Step 6: Os testes que leem o que o app gravou,** como na lista de arquivos.
- [ ] **Step 7: Nada grava JSON de estado.** Run: `grep -rn "rfl::json::write" src`. Expected: só os pedidos à rede e o `toText` (nenhum `StateFile`).
- [ ] **Step 8: Commit e push** ("As listas em binário pelo owl::serial, com o .json lido uma vez (0.1.3-beta)"). Expected: `Tests` e `X11` verdes (o X11 abre o app com os `.json` que os roteiros preparam: a migração de verdade); o `Build APK` release disparado no branch, verde.
