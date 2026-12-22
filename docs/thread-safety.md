# A análise de thread-safety do clang

**Português** · [English](thread-safety.en.md)

Pedido do usuário de 2026-12-04: "depois analisa e aplica os atributos". O clang confere, na compilação, se um dado partilhado entre threads só é tocado com o mutex dele travado. Um erro de trava passa a ser um erro de build, e não um crash raro no celular.

**Desde 2026-12-22 o mutex é o da owl-stl:** o `owl::core::Mutex` é o `owl::async::mutex<QThread>` (um `QMutex` anotado), o `MutexLocker` o `owl::async::lock`, e todo mutex partilhado leva um nome. Quem espera um deles aparece no log e no comando `threads` como `waiting for <nome>`. As threads: `docs/threads.md`.

## Como funciona

- **`src/core/threadsafety.h`**: as macros `OWL_*` (os atributos do clang; vazias em outro compilador e para o moc), `owl::core::Mutex` e `owl::core::MutexLocker`.
  - O `Mutex` é um `QMutex` anotado como *capability*. Ele herda do `QMutex`, e por isso o `QWaitCondition::wait(&mutex_)` continua aceitando-o.
  - O `MutexLocker` é o `QMutexLocker` que a análise enxerga (*scoped capability*). Com um `QMutexLocker`, que não é anotado, o membro guardado aparece como destravado.
- **`cmake/threadsafety.cmake`**: liga `-Wthread-safety -Werror=thread-safety` no clang. Vale para o `MediaPlayerApp` e para todo alvo de `tests/`. O grupo inclui o `-Wthread-safety-attributes`, que pega uma anotação mal posta que o clang ignoraria em silêncio. O Tests da nuvem compila com o clang 23, então todo push confere a análise.
  - **A prova de que ela age, e não só de que os flags estão lá:** no primeiro configure, duas compilações de teste. A leitura de um membro guardado com a trava tomada precisa compilar, e a mesma leitura sem a trava precisa falhar; se uma das duas der o contrário, o configure para. Depois disso, todo configure imprime `-- Thread-safety analysis: on, as errors (…)`. O ninja não mostra as linhas de comando, e esta é a linha a procurar no log de uma execução.
- **Como anotar:**
  - O mutex vira `owl::core::Mutex` (`mutable` se ele já era).
  - Cada membro que ele guarda ganha `OWL_GUARDED_BY(mutex_)`, depois do nome e antes do inicializador: `bool quit_ OWL_GUARDED_BY(mutex_) = false;`.
  - Cada `QMutexLocker` sobre ele vira `owl::core::MutexLocker`.
  - Uma função que espera o mutex já travado leva `OWL_REQUIRES(mutex_)`.
  - Uma função que não pode ser chamada com ele travado leva `OWL_EXCLUDES(mutex_)`.
- **O `guarded_by` só vale em membros e em variáveis globais.** Num `static` local de função, o clang o recusa. Por isso o mutex e os dados vão juntos para um `struct` de namespace anônimo, devolvido por uma função com um `static` dentro. São o `Store` do `tagapi.cpp` e o `KnownKinds` do `mediakind.cpp` (o `Store` do antigo `debuglog.cpp` saiu com ele em 2026-12-14, quando o log passou ao `owl::core::applog`).
- **O que fica de fora:**
  - um `std::atomic` lido sem trava (o `compress_` do `ThumbService`);
  - o que só uma thread toca;
  - o que é escrito uma vez antes de a thread nascer.

## Onde já está (a branch `clang-attributes`, sobre a `owl-namespaces` 0.0.20, hoje na `main`)

- `connection/gallery/tagapi.cpp`: o `Store` (o endereço da API que um teste troca, lido pelas threads de trabalho).
- `media/formats/mediakind.cpp`: o cache de tipos por extensão do `mediaKindOf()`, que antes eram dois `static` locais.
- `android/jnicall.h`: `[[nodiscard]]` no `callInt()`, cujo resultado é o motivo da chamada. O `call()` fica sem: um método Java `void` (`startActivity`) devolve um `QJniObject` vazio, que ninguém lê.

## O que falta, a aplicar depois do lote de namespace de cada categoria

As anotações mudam as mesmas linhas que o lote de namespace reescreve, que qualifica os tipos dos membros. Por isso cada arquivo é anotado depois do lote dele, num commit próprio.

| Arquivo | Mutex | O que ele guarda | Atenção |
|---|---|---|---|
| `connection/gallery/boardlogins.h` | `mutex_` (`mutable`) | `logins_` | o `state_` fica de fora |
| `connection/gallery/gallerydl.cpp` | `mutex` (global de namespace anônimo) | `cancelled`, `pids` (fora do Android) | os dois são globais: `OWL_GUARDED_BY(mutex)` vale direto |
| `connection/web/ytdlp.cpp` | `cancel_mutex` (global) | `cancelled` | — |
| `connection/web/ytdlp.cpp` | `mutex` do `prepare()` (`static` local) | `prepared` (`static` local) | vai para um `struct`, como o `KnownKinds` |
| `jobs/downloadmanager.h` | `mutex_` (`mutable`) + `wake_` | `queue_`, `running_`, `cancelled_`, `paused_`, `busy_works_`, `quit_`, `leftovers_gone_`, `folders_` | `wake_.wait(&mutex_)` no `downloadmanager.cpp:797` e `:809` |
| `jobs/reducemanager.h` | `mutex_` + `wake_` | `queue_`, `running_`, `stop_`, `quit_` | `wake_.wait` no `reducemanager.cpp:552`; o `thread_` fica de fora |
| `library/database/mediadb.h` | `mutex_` (`mutable`) | `db_` (o `sqlite3*`) | `OWL_PT_GUARDED_BY(mutex_)` se o ponteiro só muda no `open`/destrutor, senão `OWL_GUARDED_BY` |
| `library/database/mediaindex.h` | `mutex_` (`mutable`) + `wake_` | `media_`, `pending_`, `walking_`, `scanning_`, `quit_` | `wake_.wait` no `mediaindex.cpp:106` |
| `media/thumbs/seekpreview.h` | `mutex_` + `wake_` | `wanted_source_`, `wanted_ms_`, `release_`, `quit_` | `wake_.wait` no `seekpreview.cpp:101` |
| `media/thumbs/thumbservice.h` | `mutex_` (`mutable`) + `wake_` | `facts_`, `remote_`, `used_`, `jobs_`, `order_`, `probes_`, `probing_`, `borrowed_`, `quit_`, `making_`, `making_since_` | o `compress_` é atômico, e o `thread_` e o `readers_` ficam de fora; 22 travas no `.cpp` |

**O `core/logfile.cpp` fica de fora.** Ele usa `std::mutex`, `std::condition_variable` e um `std::unique_lock` destravado no meio (`lock.unlock()`). A libc++ do Android só anota o `std::mutex` com `_LIBCPP_ENABLE_THREAD_SAFETY_ANNOTATIONS`, a libstdc++ do Tests da nuvem não o anota nunca, e o `unique_lock` não é anotado em nenhuma das duas. Para entrar na análise, ele precisaria passar para `owl::core::Mutex` com `QWaitCondition` e de um locker que destrave, o que seria uma mudança de comportamento, não uma anotação.

**`lifetimebound`** (`[[clang::lifetimebound]]`, que avisa quando uma referência devolvida sobrevive ao objeto de onde veio): nenhuma função de `src/` devolve uma referência ou uma view de um parâmetro, então não há onde pô-lo. Conferido em 2026-12-04: as que devolvem uma referência ou uma view (`pair()` em `colors.h`, `of()` em `textvalues.h`, `folderKey()` em `downloadmanager.cpp`) recebem um enum ou um `bool` e devolvem dados estáticos.
