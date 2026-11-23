# Regras de código

## C++

- **Estilo Google** (`.clang-format`); todo build formata antes. Uma reformatação vai num commit só dela.
- **clangd limpo:** `clangd --check=<arquivo> --check-locations=false` não imprime nenhum diagnóstico. O clangd lê o `<build>/clangd/`, que tem cada membro dos blocos unity com o comando do bloco.
- **Nenhum `reinterpret_cast`:** os casts que uma API C impõe (JNI, FFmpeg) são `std::bit_cast`; onde a API recebe bytes, `std::span<const std::byte>`.
- Todo `src/<nome>.cpp` cujo header tem `Q_OBJECT` termina com `#include "moc_<nome>.cpp"  // IWYU pragma: keep`.
- O PCH nunca contém um header do projeto.
- Arquivo novo entra sozinho num bloco unity no próximo configure; os membros se editam no lugar.
- **Nunca grave em disco na thread da GUI**: use o `StateFile`.
- Lógica nova vem com um teste Qt Test, e recurso de interface com um teste pela tela ([Testes](Testes.md)).

## QML fortemente tipado

- O C++ entrega ao QML valores tipados: value types `Q_GADGET` + `QML_VALUE_TYPE` (membros `FINAL`, `operator==` defaulted) ou `QList`s deles, nunca `QVariantMap`/`QVariantList`.
- Todo `Q_PROPERTY` é `FINAL`; parâmetros enum de invokables são nomeados com a classe.
- No QML: nenhuma propriedade `var`, toda função com parâmetros e retorno anotados, nenhum parâmetro default, nenhum `for…of`, nenhuma arrow function local chamada depois, `pragma ComponentBehavior: Bound` onde for preciso.
- A categoria compiler do `qmllint` fica limpa (`.qmllint.ini`: `MaxWarnings=0`). A única nota aceita é "Member X of Y can be shadowed".

## Interface

- Estilo Material escuro (`#121212`), destaque cinza `#9E9E9E`, **nenhum preto puro**.
- Ícones em pares `X.svg` / `X_Dark.svg`.
- Os textos são escritos em inglês (`qsTr`/`tr`) e traduzidos em `i18n/qtmediaplayer_pt_BR.ts`. Texto novo: regenere com `lupdate`, traduza as entradas `unfinished` e confira com `lrelease` ("0 unfinished").

## O que nunca fazer

- Trocar o OpenGL ES pelo Vulkan.
- Pôr OpenSSL no APK (o TLS é o mbedTLS do FFmpeg).
- Assinar o release com a chave de debug, ou desinstalar o app num conflito de assinatura.
- Instalar pelo instalador do Android (Play Protect): só adb ou Shizuku.
