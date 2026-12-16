qt_add_library(Config STATIC)

set_source_files_properties(Config.qml
    PROPERTIES
        QT_QML_SINGLETON_TYPE true
)

# Config's colours forward to the app's Colors (io.qt.filenameprovider),
# whose qmldir sits in the folder above this one's binary dir (the app's
# build dir; the tests' app/). The module's own files go a level deeper
# (OUTPUT_DIRECTORY Config), so qmllint and qmlcachegen only look there
# unless told: without this, every binding reading Colors failed to compile
# and the cloud's all_qmllint went red.
cmake_path(GET CMAKE_CURRENT_BINARY_DIR PARENT_PATH config_import_root)

qt_add_qml_module(Config
    URI "Config"
    OUTPUT_DIRECTORY Config
    IMPORT_PATH "${config_import_root}"
    QML_FILES
        "Config.qml"
)
