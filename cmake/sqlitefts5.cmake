# The search's indexes (media.db's schema 3: media_title_fts, tag_name_fts)
# are SQLite FTS5 tables, which SQLite has only when built with it: vcpkg's
# sqlite3 feature fts5 (docs/superpowers/specs/2026-12-08-pesquisa-por-tags-
# design.md). Without it the schema 3 migration fails and nothing is found.
# vcpkg writes the features into sqlite3-vcpkg-config.h, which sqlite3.h
# includes, so the header says how the library found was built (a try_run
# would not run in the Android cross build). Include after
# find_package(unofficial-sqlite3); tst_mediadb checks the library too.
get_target_property(owl_sqlite_includes unofficial::sqlite3::sqlite3
    INTERFACE_INCLUDE_DIRECTORIES)
find_file(owl_sqlite_config sqlite3-vcpkg-config.h PATHS ${owl_sqlite_includes}
    NO_DEFAULT_PATH NO_CACHE)
if(NOT owl_sqlite_config)
    message(WARNING "couldn't find sqlite3-vcpkg-config.h to check that "
        "SQLite has FTS5; tst_mediadb checks it")
else()
    file(STRINGS ${owl_sqlite_config} owl_sqlite_fts5
        REGEX "^#define SQLITE_ENABLE_FTS5")
    if(NOT owl_sqlite_fts5)
        message(FATAL_ERROR "SQLite (${owl_sqlite_config}) was built without "
            "FTS5: the search's indexes need it. Ask vcpkg for sqlite3's "
            "feature fts5 (vcpkg.json, tests/vcpkg.json)")
    endif()
endif()
