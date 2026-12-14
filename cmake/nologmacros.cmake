# The app's code logs through src/core/applog's templates, never Qt's
# macros (the user, 2026-12-14: "o log tem que ser igual o original, com
# templates e nível dinâmico em tempo de execução, sem macros"): the
# configure stops at the first qDebug/qInfo/qWarning/qCritical/qFatal call
# or Q_LOGGING_CATEGORY in src/, with its file and line. Comments are left
# alone.
function(owl_refuse_log_macros src)
    file(GLOB_RECURSE files "${src}/*.h" "${src}/*.cpp")
    foreach(file IN LISTS files)
        file(STRINGS "${file}" lines REGEX "(qDebug|qInfo|qWarning|qCritical|qFatal|Q_LOGGING_CATEGORY)[ \t]*\\(")
        foreach(line IN LISTS lines)
            # A comment (// or a Javadoc line) may name them.
            if(line MATCHES "^[ \t]*(//|\\*|/\\*)")
                continue()
            endif()
            message(FATAL_ERROR
                "${file}: logs through a Qt macro; use src/core/applog "
                "(owl::core::applog::info(owl::core::applog::kX, \"…{}\", …)):\n${line}")
        endforeach()
    endforeach()
endfunction()
