qt_add_library(MediaControls STATIC)

target_link_libraries(MediaControls PRIVATE Qt6::Quick)

set_source_files_properties(ControlImages.qml
    PROPERTIES
        QT_QML_SINGLETON_TYPE true
)

# Its texts read the app's kinds of DrawText (io.qt.filenameprovider), whose
# qmldir sits in the folder above this one's binary dir, as Config's colours
# do (Config/CMakeLists.txt says why qmllint and qmlcachegen need it).
cmake_path(GET CMAKE_CURRENT_BINARY_DIR PARENT_PATH media_controls_import_root)

qt_add_qml_module(MediaControls
    URI "MediaControls"
    OUTPUT_DIRECTORY MediaControls
    IMPORT_PATH "${media_controls_import_root}"
    QML_FILES
        "ControlImages.qml"
        "PlaybackSeekControl.qml"
        "PlaybackRateControl.qml"
        "PlaybackControl.qml"
        "CustomSlider.qml"
        "BarButton.qml"
    RESOURCES
        # The playback bar's: Lucide (ISC, LICENSES/ISC.txt), but play, pause,
        # previous and next, drawn for the app after the user's own
        # (2026-12-23).
        "icons/bar/full-screen.svg"
        "icons/bar/files.svg"
        "icons/bar/next.svg"
        "icons/bar/pause.svg"
        "icons/bar/play.svg"
        "icons/bar/playlist.svg"
        "icons/bar/previous.svg"
        "icons/bar/repeat.svg"
        "icons/bar/repeat-1.svg"
        "icons/bar/shuffle.svg"
        "icons/Loop_Icon.svg"
        "icons/Loop_Icon_Dark.svg"
        "icons/Playlist_Icon.svg"
        "icons/Playlist_Icon_Dark.svg"
        "icons/Info_Icon.svg"
        "icons/Info_Icon_Dark.svg"
        "icons/Loop_Playlist.svg"
        "icons/Single_Loop.svg"
        "icons/Add_file.svg"
        "icons/Add_file_Dark.svg"
        "icons/Add_folder.svg"
        "icons/Add_folder_Dark.svg"
        "icons/Menu_Icon.svg"
        "icons/Menu_Icon_Dark.svg"
        "icons/Error.svg"
        "icons/Trash_Icon.svg"
        "icons/Trash_Icon_Dark.svg"
        "icons/Sort_Icon.svg"
        "icons/Sort_Icon_Dark.svg"
    DEPENDENCIES TARGET Config
)
