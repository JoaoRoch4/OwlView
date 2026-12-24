// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts
import Config
import io.qt.filenameprovider

// Over the whole app while every core makes the thumbnails the gallery lacks
// (ThumbCache, C++; the user, 2026-12-24: "trava o app praticamente"): how far
// it is and Stop, the only way out until it ends. It opens as ThumbCache starts. The app may leave the
// screen: it goes on, with a notification.
AppDialog {
    id: root

    closePolicy: ThumbCache.running ? Popup.NoAutoClose
                                    : Popup.CloseOnEscape | Popup.CloseOnPressOutside

    Connections {
        target: ThumbCache

        function onStageChanged() {
            if (ThumbCache.stage === ThumbCache.Looking)
                root.open()
        }
    }

    ColumnLayout {
        width: parent.width
        spacing: 12

        Label {
            objectName: "thumbCacheTitle"
            Layout.fillWidth: true
            text: ThumbCache.stage === ThumbCache.Finished ? qsTr("Thumbnail cache ready")
                : ThumbCache.stage === ThumbCache.Stopped ? qsTr("Stopped")
                : ThumbCache.stage === ThumbCache.Full ? qsTr("No more room")
                : ThumbCache.stage === ThumbCache.Looking ? qsTr("Looking for files…")
                : qsTr("Creating the thumbnail cache")
            color: TitleText.color
            font: TitleText.font
            wrapMode: Text.Wrap
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 6
            radius: height / 2
            color: Config.pressedColor

            Rectangle {
                objectName: "thumbCacheBar"
                width: ThumbCache.total > 0 ? parent.width * ThumbCache.done / ThumbCache.total
                     : ThumbCache.stage === ThumbCache.Finished ? parent.width : 0
                height: parent.height
                radius: height / 2
                color: Config.highlightColor
            }
        }

        Label {
            objectName: "thumbCacheCount"
            Layout.fillWidth: true
            text: ThumbCache.total > 0 ? qsTr("%1 of %2").arg(ThumbCache.done).arg(ThumbCache.total)
                                         + (ThumbCache.leftMs >= 0
                                            ? " · " + qsTr("%1 left").arg(TimeText.clock(ThumbCache.leftMs)) : "")
                : ThumbCache.stage === ThumbCache.Finished ? qsTr("Every file has its thumbnail.") : ""
            color: BodyText.color
            font: BodyText.font
        }

        Label {
            Layout.fillWidth: true
            text: ThumbCache.running ? qsTr("Every core of the phone is on it, and it gets hot. You can leave the app: it goes on.")
                : ThumbCache.stage === ThumbCache.Full ? (ThumbCache.storageSpent
                    ? qsTr("The phone has less than 1 GB free. Free some space and create it again: it goes on from here.")
                    : qsTr("The thumbnails reached their own limit, 14 GB. What was made stays."))
                : ThumbCache.stage === ThumbCache.Stopped ? qsTr("What was made stays. The next time goes on from here.")
                : ThumbCache.without > 0 ? qsTr("%n file(s) had no picture to show.", "", ThumbCache.without) : ""
            visible: text !== ""
            color: CaptionText.color
            font: CaptionText.font
            wrapMode: Text.Wrap
        }

        DialogButton {
            objectName: "thumbCacheButton"
            Layout.alignment: Qt.AlignRight
            kind: ThumbCache.running ? "danger" : "primary"
            text: ThumbCache.running ? qsTr("Stop") : qsTr("Close")
            onClicked: {
                if (ThumbCache.running)
                    ThumbCache.stop()
                else
                    root.close()
            }
        }
    }
}
