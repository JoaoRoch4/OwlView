// SPDX-License-Identifier: BSD-3-Clause

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts
import MediaControls
import Config
import io.qt.filenameprovider

// The settings panel (README §5), opened by the gear in the top corner: a
// card with Playback, Files, Downloads, Conversions, Image Board Helper,
// Language and Permissions (Android's accesses, AppAccess). What it
// sets lives in C++ (Preferences, and the speed, "Show hidden files" and the
// download quality where they already were); it only shows and passes the
// taps on. One choice open at a time.
Item {
    id: root

    required property PlaybackControl playback
    required property FileBrowserPanel files
    // Android's accesses, each a row: on when held; a tap asks for it.
    required property AppAccess access
    required property DownloadManager downloads
    required property ReduceManager reducer
    // What lies behind the card, for its glass (UiMain: Home or the video).
    property Item backdrop: null
    // The userscript's server (ScriptBridge's).
    required property BridgeServer bridge
    // The choice whose options show ("" for none).
    property string openChoice

    // The panel's hold times, as Preferences takes them.
    readonly property list<real> holds: [0.4, 0.6, 1.0]
    readonly property list<string> rateLabels: {
        const labels = []
        for (let i = 0; i < root.playback.rates.length; ++i)
            labels.push(root.rateLabel(root.playback.rates[i]))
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

    function rateLabel(rate: real): string {
        return rate.toFixed(rate * 10 % 1 ? 2 : 1) + "x"
    }

    onVisibleChanged: {
        if (!visible)
            root.openChoice = ""
    }

    // A card as every dialog is (DrawDialog: its glass, shadow and light).
    GlassSurface {
        anchors.fill: parent
        draw: DrawDialog {}
        backdrop: root.backdrop
    }

    Rectangle {
        id: card

        anchors.fill: parent
        radius: 16
        color: "transparent"

        // Taps stay on the card, away from the video below.
        MouseArea {
            anchors.fill: parent
        }

        Label {
            id: title

            height: 56
            leftPadding: 16
            verticalAlignment: Text.AlignVCenter
            text: qsTr("Settings")
            color: Config.secondaryColor
            font.pixelSize: 18
        }

        Flickable {
            anchors.top: title.bottom
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            anchors.leftMargin: 15
            anchors.rightMargin: 15
            anchors.bottomMargin: 15
            clip: true
            contentHeight: sections.implicitHeight
            boundsBehavior: Flickable.DragAndOvershootBounds
            flickDeceleration: Config.flickDeceleration
            maximumFlickVelocity: Config.flickVelocity

            ColumnLayout {
                id: sections

                width: parent.width
                spacing: 18

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 2

                    SettingsSectionTitle {
                        text: qsTr("Playback")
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
                    Layout.fillWidth: true
                    spacing: 2

                    SettingsSectionTitle {
                        text: qsTr("Files")
                    }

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
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 2

                    SettingsSectionTitle {
                        text: qsTr("Downloads")
                    }

                    // In DownloadManager.Quality's order.
                    SettingsChoice {
                        Layout.fillWidth: true
                        label: qsTr("Quality")
                        subtitle: qsTr("Up to %1 at a time.").arg(root.downloads.maxRunning)
                        options: [qsTr("1080p"), qsTr("720p"), qsTr("480p"), qsTr("Audio")]
                        current: root.downloads.quality
                        open: root.openChoice === "quality"
                        onToggled: root.toggle("quality")
                        onPicked: (index) => {
                            root.downloads.quality = index
                            root.openChoice = ""
                        }
                    }

                    // Where videos (GIFs too) and pictures are saved.
                    DownloadFolders {
                        Layout.fillWidth: true
                        downloads: root.downloads
                    }
                }

                // Not without MediaCodec (Termux:X11): no conversions there.
                ColumnLayout {
                    Layout.fillWidth: true
                    visible: root.reducer.available
                    spacing: 2

                    SettingsSectionTitle {
                        text: qsTr("Conversions")
                    }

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
                    Layout.fillWidth: true
                    spacing: 2

                    SettingsSectionTitle {
                        text: qsTr("Image Board Helper")
                    }

                    ScriptBridgeSettings {
                        Layout.fillWidth: true
                        server: root.bridge
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 2

                    SettingsSectionTitle {
                        text: qsTr("Language")
                    }

                    // The texts switch at once (AppTranslator).
                    LanguageSettings {
                        Layout.fillWidth: true
                        open: root.openChoice === "language"
                        onToggled: root.toggle("language")
                        onChosen: root.openChoice = ""
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 2

                    SettingsSectionTitle {
                        text: qsTr("Appearance")
                    }

                    // The Vulkanic Ashes glass and its blur (2026-11-20).
                    AppearanceSettings {
                        Layout.fillWidth: true
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 2

                    SettingsSectionTitle {
                        text: qsTr("Permissions")
                    }

                    // On when Android grants it; a tap asks for it, in the app
                    // or on its Settings screen (read again on return).
                    Repeater {
                        model: root.access.items

                        delegate: SettingsToggle {
                            required property accessItem modelData

                            Layout.fillWidth: true
                            objectName: "access-" + modelData.key
                            label: modelData.title
                            subtitle: modelData.detail
                            on: modelData.granted
                            onFlipped: root.access.request(modelData.key)
                        }
                    }
                }
            }
        }
    }

    component SettingsSectionTitle: Label {
        Layout.fillWidth: true
        Layout.bottomMargin: 4
        color: Config.highlightColor
        font.pixelSize: 15
        font.weight: Font.Bold
    }
}
