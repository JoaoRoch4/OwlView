# Clang's thread-safety analysis (2026-12-04, the user: "analisa e aplica os
# atributos"; src/core/threadsafety.h): a member written OWL_GUARDED_BY(m) and
# touched without that owl::core::Mutex held is a compile error. The group
# -Werror=thread-safety covers -attributes too, so an annotation clang would
# drop in silence (a lock that is no capability) fails the build as well.
# Read by the app's CMakeLists.txt and by tests/CMakeLists.txt, so the cloud's
# Tests check it on every push. Only clang has it.
include(CheckCXXSourceCompiles)

# The proof that the flags work with this compiler, not only that they are
# set: the same read of a guarded member compiles with its lock taken and
# fails without it. Two small compiles at the first configure, then cached;
# the configure stops if either answer is wrong. A static library, so a
# cross toolchain (the NDK's) has nothing to link.
function(owl_check_thread_safety)
    set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)
    list(JOIN OWL_THREAD_SAFETY_FLAGS " " CMAKE_REQUIRED_FLAGS)
    set(CMAKE_REQUIRED_QUIET ON)
    set(shared "
struct __attribute__((capability(\"mutex\"))) Lock {
  void lock() __attribute__((acquire_capability())) {}
  void unlock() __attribute__((release_capability())) {}
};
struct Shared {
  Lock lock;
  int value __attribute__((guarded_by(lock))) = 0;
};")
    check_cxx_source_compiles("${shared}
int read(Shared& shared) {
  shared.lock.lock();
  const int value = shared.value;
  shared.lock.unlock();
  return value;
}" OWL_THREAD_SAFETY_LOCKED_READ_COMPILES)
    check_cxx_source_compiles("${shared}
int read(Shared& shared) { return shared.value; }"
        OWL_THREAD_SAFETY_UNLOCKED_READ_COMPILES)
    if(NOT OWL_THREAD_SAFETY_LOCKED_READ_COMPILES)
        message(FATAL_ERROR "Thread-safety analysis: a guarded read with its "
            "lock held doesn't compile with ${CMAKE_REQUIRED_FLAGS} "
            "(cmake/threadsafety.cmake; CMakeFiles/CMakeConfigureLog.yaml)")
    endif()
    if(OWL_THREAD_SAFETY_UNLOCKED_READ_COMPILES)
        message(FATAL_ERROR "Thread-safety analysis: a guarded read without "
            "its lock compiles with ${CMAKE_REQUIRED_FLAGS}: the analysis is "
            "off (cmake/threadsafety.cmake)")
    endif()
    message(STATUS "Thread-safety analysis: on, as errors "
        "(${CMAKE_REQUIRED_FLAGS}); an unlocked guarded read fails to compile")
endfunction()

if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    set(OWL_THREAD_SAFETY_FLAGS -Wthread-safety -Werror=thread-safety)
    owl_check_thread_safety()
else()
    set(OWL_THREAD_SAFETY_FLAGS)
    message(STATUS "Thread-safety analysis: off (${CMAKE_CXX_COMPILER_ID} "
        "has none; OWL_* attributes are empty)")
endif()
