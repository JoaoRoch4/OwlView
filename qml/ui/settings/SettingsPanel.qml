// SPDX-License-Identifier: BSD-3-Clause

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts
import MediaControls
import Config
import io.qt.filenameprovider

// The settings window (README §5; the user's request of 2026-11-23: "faz a
// janela própria de configurações com abas"), opened by the gear in the top
// corner: a TabWindow filling the screen, a tab for each section
// (SettingsTabs, C++: Playback, Files, Downloads, Conversions, Image Board
// Helper, Language, Appearance, Permissions). What it sets lives in C++
// (Preferences, and the speed, "Show hidden files" and the download
// quality where they already were); it only shows and passes the taps on.
// One choice open at a time, none after another tab.
TabWindow {
    id: root

    required property PlaybackControl playback
    required property FileBrowserPanel files
    // Android's accesses, each a row: on when held; a tap asks for it.
    required property AppAccess access
    required property DownloadManager downloads
    required property ReduceManager reducer
    // The userscript's server (ScriptBridge's).
    required property BridgeServer bridge
    // The app's commands, which the log window's box runs (UiMain's).
    required property AppCommands commands
    // The choice whose options show ("" for none).
    property string openChoice

    // The panel's hold times, as Preferences takes them.
    readonly property list<real> holds: [0.4, 0.6, 1.0]
    readonly property list<string> rateLabels: {
        const labels = []
        for (let i = 0; i < root.playback.rates.length; ++i)
            labels.push(root.playback.rateLabel(root.playback.rates[i]))
        return labels
    }
    // Which of holds is Preferences.holdSeconds (0.6 when none is).
    readonly property int holdIndex: {
        for (let i = 0; i < root.holds.length; ++i) {
            if (Math.abs(root.holds[i] - Preferences.holdSeconds) < 0.01)
                return i
        }
        return 1
    }

    function toggle(choice: string) {
        root.openChoice = root.openChoice === choice ? "" : choice
    }

    title: qsTr("Settings")
    tabs: SettingsTabs {
        conversions: root.reducer.available
    }

    onVisibleChanged: {
        if (!visible)
            root.openChoice = ""
    }

    Connections {
        target: root.tabs

        function onCurrentChanged(): void {
            root.openChoice = ""
        }
    }

    ColumnLayout {
        objectName: "page-playback"
        width: parent.width
        visible: root.tabs.current === "playback"
        spacing: 2

        SoundBoost {
            Layout.fillWidth: true
        }

        FullScreenFillChoice {
            Layout.fillWidth: true
        }

        // The user, 2026-12-24: "um scroll infinito no modo visualização".
        SettingsToggle {
            objectName: "swipePages"
            Layout.fillWidth: true
            label: qsTr("Endless scrolling")
            subtitle: qsTr("In the player, the pictures and the videos are one strip, glued to each other, to scroll. Tap to show or hide the controls.")
            on: Preferences.swipePages
            onFlipped: Preferences.swipePages = !Preferences.swipePages
        }

        // The arrows beside the player's infinity.
        SettingsToggle {
            objectName: "swipeSideways"
            Layout.fillWidth: true
            visible: Preferences.swipePages
            label: qsTr("Scroll it sideways")
            subtitle: qsTr("Off, it goes up and down. The arrows at the player's top turn it too.")
            on: Preferences.swipeSideways
            onFlipped: Preferences.swipeSideways = !Preferences.swipeSideways
        }

        SettingsChoice {
            Layout.fillWidth: true
            label: qsTr("Speed")
            options: root.rateLabels
            current: root.playback.rateIndex
            open: root.openChoice === "rate"
            onToggled: root.toggle("rate")
            onPicked: (index) => {
                root.playback.rateIndex = index
                root.openChoice = ""
            }
        }

        SettingsToggle {
            Layout.fillWidth: true
            label: qsTr("Resume where it was left")
            subtitle: qsTr("Reopening the app brings the playlist back, paused at its position.")
            on: Preferences.resume
            onFlipped: Preferences.resume = !Preferences.resume
        }

        SettingsToggle {
            Layout.fillWidth: true
            label: qsTr("Keep the screen on while playing")
            subtitle: qsTr("Paused, it turns off as usual.")
            on: Preferences.keepScreenOn
            onFlipped: Preferences.keepScreenOn = !Preferences.keepScreenOn
        }

        // The user, 2026-12-24: "Faz o pip do owlview".
        SettingsToggle {
            objectName: "autoPictureInPicture"
            Layout.fillWidth: true
            label: qsTr("Small window when leaving the app")
            subtitle: qsTr("A video that plays goes on over the other apps (picture-in-picture). Its button on the player works either way.")
            on: Preferences.autoPictureInPicture
            onFlipped: Preferences.autoPictureInPicture = !Preferences.autoPictureInPicture
        }

        // In Preferences.ControlsStyle's order.
        SettingsChoice {
            Layout.fillWidth: true
            label: qsTr("Playback controls")
            subtitle: qsTr("Over the video: a bar across the bottom, or a floating panel off the edges.")
            options: [qsTr("Bar"), qsTr("Floating")]
            current: Preferences.controlsStyle
            open: root.openChoice === "controls"
            onToggled: root.toggle("controls")
            onPicked: (index) => {
                Preferences.controlsStyle = index
                root.openChoice = ""
            }
        }
    }

    ColumnLayout {
        objectName: "page-files"
        width: parent.width
        visible: root.tabs.current === "files"
        spacing: 2

        SettingsToggle {
            Layout.fillWidth: true
            label: qsTr("Show hidden files")
            subtitle: qsTr("Names starting with a dot.")
            on: root.files.showHidden
            onFlipped: root.files.showHidden = !root.files.showHidden
        }

        SettingsChoice {
            Layout.fillWidth: true
            label: qsTr("Hold to open the item menu")
            options: [qsTr("0.4 s"), qsTr("0.6 s"), qsTr("1.0 s")]
            current: root.holdIndex
            open: root.openChoice === "hold"
            onToggled: root.toggle("hold")
            onPicked: (index) => {
                Preferences.holdSeconds = root.holds[index]
                root.openChoice = ""
            }
        }

        // In Preferences.HoldPreview's order.
        SettingsChoice {
            Layout.fillWidth: true
            label: qsTr("Hold a video's picture")
            subtitle: qsTr("Play needs the video paused; the drawers pause it.")
            options: [qsTr("Slides"), qsTr("Play")]
            current: Preferences.holdPreview
            open: root.openChoice === "preview"
            onToggled: root.toggle("preview")
            onPicked: (index) => {
                Preferences.holdPreview = index
                root.openChoice = ""
            }
        }

        // The Image Board Helper's previewSound (2026-11-16).
        SettingsToggle {
            Layout.fillWidth: true
            label: qsTr("Hold preview with sound")
            subtitle: qsTr("The held video plays with its sound; muted otherwise.")
            enabled: Preferences.holdPreview === Preferences.Play
            on: Preferences.previewSound
            onFlipped: Preferences.previewSound = !Preferences.previewSound
        }

        // ThumbService's pages as WebP or plain BMP, and Redo
        // thumbnails (2026-11-18).
        ThumbSettings {
            Layout.fillWidth: true
        }

        FreeMemory {
            Layout.fillWidth: true
        }

        // The tags of a folder every level down, and Redo all
        // (2026-12-14).
        TagScanSettings {
            Layout.fillWidth: true
        }
    }

    ColumnLayout {
        objectName: "page-downloads"
        width: parent.width
        visible: root.tabs.current === "downloads"
        spacing: 2

        // In DownloadManager.Quality's order.
        SettingsChoice {
            Layout.fillWidth: true
            label: qsTr("Quality")
            options: [qsTr("1080p"), qsTr("720p"), qsTr("480p"), qsTr("Audio")]
            current: root.downloads.quality
            open: root.openChoice === "quality"
            onToggled: root.toggle("quality")
            onPicked: (index) => {
                root.downloads.quality = index
                root.openChoice = ""
            }
        }

        DownloadsAtATime {
            Layout.fillWidth: true
            downloads: root.downloads
        }

        // Where videos (GIFs too) and pictures are saved.
        DownloadFolders {
            Layout.fillWidth: true
            downloads: root.downloads
        }
    }

    // Not without MediaCodec (Termux:X11): no conversions there.
    ColumnLayout {
        objectName: "page-conversions"
        width: parent.width
        visible: root.tabs.current === "conversions"
        spacing: 2

        SettingsToggle {
            Layout.fillWidth: true
            label: qsTr("Offer a 1080p copy")
            subtitle: qsTr("When a video past 1080p60 opens.")
            on: Preferences.offerReduce
            onFlipped: Preferences.offerReduce = !Preferences.offerReduce
        }

        // In Preferences.ReduceDestination's order.
        SettingsChoice {
            Layout.fillWidth: true
            label: qsTr("Where the copy goes")
            options: [qsTr("Ask each time"), qsTr("Beside the original"),
                      qsTr("In place of the original"),
                      qsTr("In %1").arg(root.reducer.folderName)]
            current: Preferences.reduceDestination
            open: root.openChoice === "destination"
            onToggled: root.toggle("destination")
            onPicked: (index) => {
                Preferences.reduceDestination = index
                root.openChoice = ""
            }
        }
    }

    // The userscript's server (ScriptBridgeSettings): the switch,
    // and the token to paste into the script while it is on.
    ColumnLayout {
        objectName: "page-bridge"
        width: parent.width
        visible: root.tabs.current === "bridge"
        spacing: 2

        ScriptBridgeSettings {
            Layout.fillWidth: true
            server: root.bridge
        }
    }

    ColumnLayout {
        objectName: "page-language"
        width: parent.width
        visible: root.tabs.current === "language"
        spacing: 2

        // The texts switch at once (AppTranslator).
        LanguageSettings {
            Layout.fillWidth: true
            open: root.openChoice === "language"
            onToggled: root.toggle("language")
            onChosen: root.openChoice = ""
        }
    }

    ColumnLayout {
        objectName: "page-appearance"
        width: parent.width
        visible: root.tabs.current === "appearance"
        spacing: 2

        // The Vulkanic Ashes glass and its blur (2026-11-20).
        AppearanceSettings {
            Layout.fillWidth: true
        }
    }

    ColumnLayout {
        objectName: "page-permissions"
        width: parent.width
        visible: root.tabs.current === "permissions"
        spacing: 2

        AccessSettings {
            Layout.fillWidth: true
            access: root.access
        }

        AppReset {
            Layout.fillWidth: true
            access: root.access
        }
    }

    // The log's window; its level is chosen there (the user, 2026-12-14:
    // "tira aquela escolha nos configs deixa só no modal").
    ColumnLayout {
        objectName: "page-log"
        width: parent.width
        visible: root.tabs.current === "log"
        spacing: 2

        LogSettings {
            Layout.fillWidth: true
            commands: root.commands
        }
    }

    ColumnLayout {
        objectName: "page-credits"
        width: parent.width
        visible: root.tabs.current === "credits"
        spacing: 2

        // Everyone's credits and licences (2026-12-23).
        CreditsSettings {
            Layout.fillWidth: true
        }
    }
}
