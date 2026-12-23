qt_add_library(Ui STATIC)

set_source_files_properties(app/Images.qml
    PROPERTIES
        QT_QML_SINGLETON_TYPE true
)

# SVG pictures (VectorPicture.qml, loaded by Main.qml only while one shows)
# need QtQuick.VectorImage, which Termux's Qt lacks: there the file stays
# out of the module, or qmllint (every build's lint) fails on its import.
find_package(Qt6 QUIET COMPONENTS QuickVectorImage)
set(VECTOR_PICTURE "")
if(ANDROID OR TARGET Qt6::QuickVectorImage)
    set(VECTOR_PICTURE "player/VectorPicture.qml")
endif()

qt_add_qml_module(Ui
    URI "Ui"
    QML_FILES
        "app/Main.qml"
        "app/Images.qml"
        "windows/InfoWindow.qml"
        "windows/TagWindow.qml"
        "player/PlayerMenuBar.qml"
        "drawers/PlaylistInfo.qml"
        "drawers/PlaylistTabs.qml"
        "drawers/PlaylistsDialog.qml"
        "app/StatusNotice.qml"
        "app/UrlPopup.qml"
        "app/ErrorPopup.qml"
        "player/VideoGestures.qml"
        "drawers/FileBrowserPanel.qml"
        "drawers/SceneThumbnail.qml"
        "widgets/LongPicture.qml"
        "widgets/OnScreenImage.qml"
        "widgets/SearchBox.qml"
        "player/ReturnButton.qml"
        "drawers/DownloadsView.qml"
        "drawers/DownloadFolders.qml"
        "drawers/ItemActions.qml"
        "player/AspectMenu.qml"
        "player/RateMenu.qml"
        "widgets/SmoothMenu.qml"
        "app/EdgeDrag.qml"
        "widgets/SlidingPanel.qml"
        "drawers/MediaDrawer.qml"
        "widgets/Icon.qml"
        "widgets/HeaderButton.qml"
        "drawers/ViewButton.qml"
        "drawers/ViewMenu.qml"
        "home/FeedNav.qml"
        "look/EqualizerBars.qml"
        "drawers/FileIcon.qml"
        "drawers/MediaTile.qml"
        "drawers/MediaLine.qml"
        "drawers/FolderRow.qml"
        "drawers/TileView.qml"
        "player/PinchZoom.qml"
        "app/ReducePrompt.qml"
        "drawers/ReductionsView.qml"
        "player/ComicView.qml"
        ${VECTOR_PICTURE}
        "home/HomeScreen.qml"
        "home/HomeForYou.qml"
        "home/HomeRow.qml"
        "home/HomeGrid.qml"
        "home/HomeListBar.qml"
        "home/HomeMasonry.qml"
        "home/HomeMasonryTile.qml"
        "home/HomeMediaView.qml"
        "home/HomeFolders.qml"
        "home/HomePlaylists.qml"
        "home/HomeRail.qml"
        "home/RailShade.qml"
        "home/RailSwipe.qml"
        "home/HomeTools.qml"
        "player/IdleHide.qml"
        "settings/AppearanceSettings.qml"
        "settings/LogSettings.qml"
        "windows/LogView.qml"
        "windows/LogWindow.qml"
        "windows/BridgeLogWindow.qml"
        "player/FullScreenFillChoice.qml"
        "look/EasedShade.qml"
        "look/BarShadow.qml"
        "look/ShadowCast.qml"
        "look/EdgeGlow.qml"
        "player/ControlsSurface.qml"
        "player/VideoStage.qml"
        "player/StagePicture.qml"
        "player/StageCover.qml"
        "player/Preloader.qml"
        "app/TopCorner.qml"
        "app/UiMain.qml"
        "app/BackScope.qml"
        "app/EdgePulls.qml"
        "player/PlayerControls.qml"
        "app/RestartButton.qml"
        "look/GlassSurface.qml"
        "widgets/DrawnText.qml"
        "look/GroundLight.qml"
        "widgets/ScrollGoal.qml"
        "widgets/ScrollTop.qml"
        "home/HomeSortMenu.qml"
        "home/HomeTile.qml"
        "home/HomeLine.qml"
        "home/HomeBrowseRow.qml"
        "settings/SectionLabel.qml"
        "drawers/NewBadge.qml"
        "widgets/CircleButton.qml"
        "settings/SettingsPanel.qml"
        "widgets/IconTabs.qml"
        "windows/TabWindow.qml"
        "windows/TagSuggestionList.qml"
        "widgets/TextTabs.qml"
        "settings/SettingsToggle.qml"
        "settings/ScriptBridgeSettings.qml"
        "settings/TagScanSettings.qml"
        "settings/ThumbSettings.qml"
        "settings/LanguageSettings.qml"
        "settings/SettingsChoice.qml"
        "settings/SettingsOption.qml"
        "widgets/AppDialog.qml"
        "widgets/DialogButton.qml"
        "widgets/OutlinedField.qml"
        "widgets/ConfirmDialog.qml"
        "app/LinkChoice.qml"
        "drawers/RenameDialog.qml"
        "app/Toast.qml"
        "home/HomeTileMenu.qml"
    RESOURCES
        "icons/Shadow.png"
        # Material Icons (Apache-2.0), white, for the item menu (ItemActions.qml).
        "icons/cut.svg"
        "icons/copy.svg"
        "icons/paste.svg"
        "icons/download.svg"
        # Its own (BSD-3-Clause), Lucide's grid: the aspect submenu's row.
        "icons/aspect-ratio.svg"
        "icons/more_vert.svg"
        "icons/Shadow@2x.png"
        "icons/Default_CoverArt.svg"
        # A file with no picture (FileIcons, C++), in the app's two colours. The
        # types the app doesn't list wait in icons/types/later/, out of the
        # APK (the user, 2026-12-23: "E os outros gurda pra depois").
        "icons/types/cone.svg"
        "icons/types/film.svg"
        "icons/types/gif.svg"
        "icons/types/ico.svg"
        "icons/types/music.svg"
        "icons/types/picture.svg"
        "icons/types/png.svg"
        "icons/types/raw.svg"
        "icons/types/tiff.svg"
        "icons/types/vector.svg"
        "icons/types/video.svg"
        "icons/types/wave.svg"
        # From Qt's File System Explorer example (BSD-3-Clause), drawn in
        # currentColor and colored in FileBrowserPanel.qml.
        "icons/file_drawer.svg"
        "icons/folder_closed.svg"
        "icons/folder_open.svg"
        # Lucide (ISC, LICENSES/ISC.txt), drawn white: the drawers' headers
        # and the view button.
        "icons/arrow-left.svg"
        "icons/arrow-up.svg"
        "icons/shrink.svg"
        "icons/search.svg"
        "icons/play_back.svg"
        "icons/link.svg"
        "icons/chevron-down.svg"
        "icons/chevron-up.svg"
        "icons/arrow-up-to-line.svg"
        "icons/arrow-down-to-line.svg"
        "icons/square.svg"
        "icons/columns-2.svg"
        "icons/masonry.svg"
        "icons/glass-grain.svg"
        "icons/grid-2x2.svg"
        "icons/grid-3x3.svg"
        "icons/eye.svg"
        "icons/eye-off.svg"
        "icons/list.svg"
        # The home screen's tab and the player's close button.
        "icons/house.svg"
        "icons/x.svg"
        # In place of the emoji and symbols the UI wrote (2026-11-24, the
        # user's request: "identifica todos os emojis usados na UI e os
        # substitui por SVG", for a cleaner app).
        "icons/check.svg"
        "icons/plus.svg"
        "icons/rotate-ccw.svg"
        "icons/pause.svg"
        "icons/play.svg"
        "icons/history.svg"
        "icons/star.svg"
        "icons/tag.svg"
        "icons/globe.svg"
        "icons/smartphone.svg"
        "icons/drag-handle.svg"
        # Home's Playlists tab (HomeTabs): MediaControls' bar/playlist.svg in
        # one line, tinted as every icons/*.svg.
        "icons/playlist.svg"
        "icons/archive.svg"
        "icons/settings.svg"
    DEPENDENCIES
        TARGET Config
        TARGET MediaControls
)

# The glass's blur (look/GlassSurface.qml), two passes of its own in place of
# MultiEffect's levels (the user, 2026-12-20: "Desfoque próprio, mesmo
# raio"): look/shaders/<name>.frag.qsb in the module's resources.
find_package(Qt6 REQUIRED COMPONENTS ShaderTools)
qt_add_shaders(Ui "glass_shaders"
    PREFIX "/qt/qml/Ui"
    FILES
        "look/shaders/glassblurh.frag"
        "look/shaders/glassblurv.frag"
)
