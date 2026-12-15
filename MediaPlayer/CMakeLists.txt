qt_add_library(MediaPlayer STATIC)

set_source_files_properties(Images.qml
    PROPERTIES
        QT_QML_SINGLETON_TYPE true
)

# SVG pictures (VectorPicture.qml, loaded by Main.qml only while one shows)
# need QtQuick.VectorImage, which Termux's Qt lacks: there the file stays
# out of the module, or qmllint (every build's lint) fails on its import.
find_package(Qt6 QUIET COMPONENTS QuickVectorImage)
set(VECTOR_PICTURE "")
if(ANDROID OR TARGET Qt6::QuickVectorImage)
    set(VECTOR_PICTURE "VectorPicture.qml")
endif()

qt_add_qml_module(MediaPlayer
    URI "MediaPlayer"
    QML_FILES
        "Main.qml"
        "Images.qml"
        "InfoWindow.qml"
        "TagWindow.qml"
        "PlayerMenuBar.qml"
        "PlaylistInfo.qml"
        "PlaylistTabs.qml"
        "PlaylistsDialog.qml"
        "StatusNotice.qml"
        "UrlPopup.qml"
        "ErrorPopup.qml"
        "VideoGestures.qml"
        "FileBrowserPanel.qml"
        "SceneThumbnail.qml"
        "OnScreenImage.qml"
        "SearchBox.qml"
        "ReturnButton.qml"
        "DownloadsView.qml"
        "DownloadFolders.qml"
        "ItemActions.qml"
        "AspectMenu.qml"
        "SmoothMenu.qml"
        "EdgeDrag.qml"
        "SlidingPanel.qml"
        "MediaDrawer.qml"
        "Icon.qml"
        "HeaderButton.qml"
        "ViewButton.qml"
        "EqualizerBars.qml"
        "ExtBadge.qml"
        "MediaTile.qml"
        "MediaLine.qml"
        "FolderRow.qml"
        "TileView.qml"
        "PinchZoom.qml"
        "ReducePrompt.qml"
        "ReductionsView.qml"
        "ComicView.qml"
        ${VECTOR_PICTURE}
        "HomeScreen.qml"
        "HomeForYou.qml"
        "HomeRow.qml"
        "HomeGrid.qml"
        "HomeListBar.qml"
        "HomeMasonry.qml"
        "HomeMasonryTile.qml"
        "HomeMediaView.qml"
        "HomeFolders.qml"
        "HomePlaylists.qml"
        "HomeRail.qml"
        "RailShade.qml"
        "RailSwipe.qml"
        "HomeTools.qml"
        "IdleHide.qml"
        "AppearanceSettings.qml"
        "LogSettings.qml"
        "LogView.qml"
        "LogWindow.qml"
        "FullScreenFillChoice.qml"
        "EasedShade.qml"
        "BarShadow.qml"
        "ShadowCast.qml"
        "ControlsSurface.qml"
        "VideoStage.qml"
        "TopCorner.qml"
        "UiMain.qml"
        "BackScope.qml"
        "EdgePulls.qml"
        "PlayerControls.qml"
        "RestartButton.qml"
        "GlassSurface.qml"
        "DrawnText.qml"
        "GroundLight.qml"
        "ScrollTop.qml"
        "HomeSortMenu.qml"
        "HomeTile.qml"
        "HomeViewMenu.qml"
        "HomeLine.qml"
        "HomeBrowseRow.qml"
        "SectionLabel.qml"
        "NewBadge.qml"
        "CircleButton.qml"
        "SettingsPanel.qml"
        "IconTabs.qml"
        "TabWindow.qml"
        "TagSuggestionList.qml"
        "TextTabs.qml"
        "SettingsToggle.qml"
        "ScriptBridgeSettings.qml"
        "TagScanSettings.qml"
        "ThumbSettings.qml"
        "LanguageSettings.qml"
        "SettingsChoice.qml"
        "AppDialog.qml"
        "DialogButton.qml"
        "OutlinedField.qml"
        "ConfirmDialog.qml"
        "LinkChoice.qml"
        "RenameDialog.qml"
        "Toast.qml"
        "HomeTileMenu.qml"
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
        "icons/Movie_Icon_Dark.svg"
        "icons/Movie_Icon.svg"
        "icons/Music_Icon_Dark.svg"
        "icons/Music_Icon.svg"
        # From Qt's File System Explorer example (BSD-3-Clause), drawn in
        # currentColor and colored in FileBrowserPanel.qml.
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
        "icons/square.svg"
        "icons/columns-2.svg"
        "icons/masonry.svg"
        "icons/glass-grain.svg"
        "icons/grid-2x2.svg"
        "icons/grid-3x3.svg"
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
        # Home's Playlists tab (HomeTabs): MediaControls' Playlist_Icon_Dark,
        # white, tinted in light as every icons/*.svg.
        "icons/playlist.svg"
        "icons/archive.svg"
        "icons/settings.svg"
    DEPENDENCIES
        TARGET Config
        TARGET MediaControls
)
