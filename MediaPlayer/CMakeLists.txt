qt_add_library(MediaPlayer STATIC)

set_source_files_properties(Images.qml
    PROPERTIES
        QT_QML_SINGLETON_TYPE true
)

qt_add_qml_module(MediaPlayer
    URI "MediaPlayer"
    QML_FILES
        "Main.qml"
        "Images.qml"
        "MetadataInfo.qml"
        "PlayerMenuBar.qml"
        "PlaylistInfo.qml"
        "UrlPopup.qml"
        "SettingsInfo.qml"
        "ErrorPopup.qml"
        "VideoGestures.qml"
        "FileBrowserPanel.qml"
        "SceneThumbnail.qml"
        "SearchField.qml"
        "DownloadsView.qml"
        "ItemActions.qml"
        "SmoothMenu.qml"
        "EdgeDrag.qml"
    RESOURCES
        "icons/Shadow.png"
        # Material Icons (Apache-2.0), white, for the item menu (ItemActions.qml).
        "icons/cut.svg"
        "icons/copy.svg"
        "icons/paste.svg"
        "icons/download.svg"
        "icons/Shadow@2x.png"
        "icons/Default_CoverArt.svg"
        "icons/Movie_Active.svg"
        "icons/Movie_Icon_Dark.svg"
        "icons/Movie_Icon.svg"
        "icons/Music_Active.svg"
        "icons/Music_Icon_Dark.svg"
        "icons/Music_Icon.svg"
        "icons/Warning_Icon.svg"
        # From Qt's File System Explorer example (BSD-3-Clause), drawn in
        # currentColor and colored in FileBrowserPanel.qml.
        "icons/folder_closed.svg"
        "icons/folder_open.svg"
    DEPENDENCIES
        TARGET Config
        TARGET MediaControls
)
