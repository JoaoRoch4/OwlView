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
        "AudioControl.qml"
        "ControlImages.qml"
        "PlaybackSeekControl.qml"
        "PlaybackRateControl.qml"
        "PlaybackControl.qml"
        "CustomSlider.qml"
        "CustomButton.qml"
        "BarButton.qml"
        "CenterTransport.qml"
    RESOURCES
        "icons/Rate_Icon.svg"
        "icons/Rate_Icon_Dark.svg"
        "icons/Loop_Icon.svg"
        "icons/Loop_Icon_Dark.svg"
        "icons/Play_Icon.svg"
        "icons/Previous_Icon.svg"
        "icons/Previous_Icon_Dark.svg"
        "icons/Next_Icon.svg"
        "icons/Next_Icon_Dark.svg"
        "icons/Shuffle_Icon.svg"
        "icons/Volume_Icon.svg"
        "icons/Volume_Icon_Dark.svg"
        "icons/Playlist_Icon.svg"
        "icons/Playlist_Icon_Dark.svg"
        "icons/Info_Icon.svg"
        "icons/Info_Icon_Dark.svg"
        "icons/FullScreen_Icon.svg"
        "icons/FullScreen_Icon_Dark.svg"
        "icons/Stop_Icon.svg"
        "icons/Loop_Playlist.svg"
        "icons/Single_Loop.svg"
        "icons/Playlist_Active.svg"
        "icons/Add_file.svg"
        "icons/Add_file_Dark.svg"
        "icons/Add_folder.svg"
        "icons/Add_folder_Dark.svg"
        "icons/Shuffle_Icon_Dark.svg"
        "icons/Shuffle_Active.svg"
        "icons/Menu_Icon.svg"
        "icons/Menu_Icon_Dark.svg"
        "icons/Mute_Icon.svg"
        "icons/Mute_Icon_Dark.svg"
        "icons/Error.svg"
        "icons/Trash_Icon.svg"
        "icons/Trash_Icon_Dark.svg"
        "icons/Sort_Icon.svg"
        "icons/Sort_Icon_Dark.svg"
    DEPENDENCIES TARGET Config
)
