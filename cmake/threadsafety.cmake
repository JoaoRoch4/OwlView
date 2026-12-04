# Clang's thread-safety analysis (2026-12-04, the user: "analisa e aplica os
# atributos"; src/core/threadsafety.h): a member written OWL_GUARDED_BY(m) and
# touched without that owl::core::Mutex held is a compile error. The group
# -Werror=thread-safety covers -attributes too, so an annotation clang would
# drop in silence (a lock that is no capability) fails the build as well.
# Read by the app's CMakeLists.txt and by tests/CMakeLists.txt, so the cloud's
# Tests check it on every push. Only clang has it.
if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    set(OWL_THREAD_SAFETY_FLAGS -Wthread-safety -Werror=thread-safety)
else()
    set(OWL_THREAD_SAFETY_FLAGS)
endif()
