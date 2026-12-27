// SPDX-License-Identifier: BSD-3-Clause

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts
import Config
import io.qt.filenameprovider

// The debuggable apps' own profiler (the user, 2026-12-27: "Coloca também um
// profiler dentro dos apps de debug para o próprio app gerar uma call stack e
// um frame graph"), from Settings → Log. "Record" closes the window, so the
// app is used as ever, and after ten seconds it is back with the flame graph;
// "Call stacks" shows what every thread is in now. Save puts what is shown in
// a file of the Download folder. Profiler (C++) does the work.
AppDialog {
    id: root

    // It was this window that asked for the recording.
    property bool recording: false

    // Whose code a block's colour says.
    readonly property list<string> owners: [qsTr("The app"), qsTr("Qt"), qsTr("Libraries")]

    objectName: "profilerWindow"
    padding: 0
    width: Math.min(720, (root.Overlay.overlay ? root.Overlay.overlay.width : 720) - 16)
    height: Math.min(860, (root.Overlay.overlay ? root.Overlay.overlay.height : 860) - 48)

    draw: DrawProfilerWindow {}

    Connections {
        target: Profiler

        function onWindowAsked(): void {
            root.open()
        }

        function onRecorded(): void {
            if (root.recording)
                root.open()
            root.recording = false
        }

        function onSaved(path: string): void {
            toast.show(qsTr("Saved in %1").arg(path))
        }

        function onSaveFailed(reason: string): void {
            toast.show(qsTr("Couldn't save it: %1").arg(reason))
        }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        RowLayout {
            Layout.fillWidth: true
            Layout.preferredHeight: 56
            Layout.leftMargin: 20
            Layout.rightMargin: 4
            spacing: 8

            Label {
                text: qsTr("Profiler")
                color: HeadingText.color
                font: HeadingText.font
            }

            Label {
                objectName: "profilerSummary"
                Layout.fillWidth: true
                visible: Profiler.view === Profiler.Graph
                text: Profiler.summary
                elide: Text.ElideRight
                color: CaptionText.color
                font: CaptionText.font
            }

            Item {
                Layout.fillWidth: true
                visible: Profiler.view !== Profiler.Graph
            }

            CircleButton {
                objectName: "profilerSave"
                visible: Profiler.state === Profiler.Idle && Profiler.view !== Profiler.Nothing
                source: "../icons/download.svg"
                Accessible.name: qsTr("Save")
                onClicked: Profiler.save()
            }

            CircleButton {
                objectName: "profilerClose"
                source: "../icons/x.svg"
                Accessible.name: qsTr("Close")
                onClicked: root.close()
            }
        }

        // What to do; while it is at it, how it goes.
        RowLayout {
            Layout.fillWidth: true
            Layout.leftMargin: 16
            Layout.rightMargin: 16
            spacing: 8

            DialogButton {
                objectName: "profilerRecord"
                visible: Profiler.state === Profiler.Idle
                kind: "primary"
                text: qsTr("Record 10 s")
                onClicked: {
                    root.recording = Profiler.record(10)
                    if (root.recording)
                        root.close()
                }
            }

            DialogButton {
                objectName: "profilerStacks"
                visible: Profiler.state === Profiler.Idle
                text: qsTr("Call stacks")
                onClicked: Profiler.look()
            }

            DialogButton {
                objectName: "profilerStop"
                visible: Profiler.state === Profiler.Recording
                kind: "primary"
                text: qsTr("Stop")
                onClicked: Profiler.stop()
            }

            Label {
                objectName: "profilerState"
                Layout.fillWidth: true
                text: Profiler.state === Profiler.Recording ? qsTr("Recording, %1 s left").arg(Profiler.left)
                    : Profiler.state === Profiler.Reading ? qsTr("Reading the functions' names…") : ""
                elide: Text.ElideRight
                color: CaptionText.color
                font: CaptionText.font
            }
        }

        Label {
            objectName: "profilerHint"
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.margins: 24
            visible: Profiler.view === Profiler.Nothing
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            wrapMode: Text.Wrap
            text: qsTr("Record, then use the app: the window closes and is back after 10 seconds, with the time each function took.")
            color: HintText.color
            font: HintText.font
        }

        // The colours.
        Row {
            Layout.leftMargin: 16
            Layout.topMargin: 12
            visible: Profiler.view === Profiler.Graph
            spacing: 16

            Repeater {
                model: root.owners

                delegate: Row {
                    id: owner

                    required property int index
                    required property string modelData

                    spacing: 6

                    Rectangle {
                        anchors.verticalCenter: parent.verticalCenter
                        width: 10
                        height: 10
                        radius: 2
                        color: graph.hueOf(owner.index)
                    }

                    Label {
                        text: owner.modelData
                        color: CaptionText.color
                        font: CaptionText.font
                    }
                }
            }
        }

        FlameGraph {
            id: graph

            objectName: "flameGraph"
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.margins: 12
            visible: Profiler.view === Profiler.Graph
        }

        // The tapped function, whole.
        ColumnLayout {
            Layout.fillWidth: true
            Layout.leftMargin: 16
            Layout.rightMargin: 16
            Layout.bottomMargin: 16
            visible: Profiler.view === Profiler.Graph
            spacing: 2

            Label {
                objectName: "profilerFocus"
                Layout.fillWidth: true
                text: Profiler.focusName
                wrapMode: Text.WrapAnywhere
                maximumLineCount: 4
                elide: Text.ElideRight
                color: BodyText.color
                font: BodyText.font
            }

            Label {
                objectName: "profilerFocusTime"
                Layout.fillWidth: true
                text: Profiler.focusFile === "" ? Profiler.focusTime
                                                : Profiler.focusTime + " · " + Profiler.focusFile
                elide: Text.ElideRight
                color: CaptionText.color
                font: CaptionText.font
            }
        }

        // The call stacks: a thread, and under it its functions, the one it
        // is in first.
        ListView {
            objectName: "profilerStackList"
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.margins: 16
            visible: Profiler.view === Profiler.Stacks
            clip: true
            model: Profiler.stacks
            ScrollBar.vertical: ScrollBar {}

            delegate: Label {
                id: line

                required property string modelData
                readonly property bool thread: !line.modelData.startsWith(" ")

                width: ListView.view.width
                topPadding: line.thread ? 12 : 1
                text: line.modelData
                wrapMode: Text.WrapAnywhere
                color: line.thread ? Config.secondaryColor : CaptionText.color
                font.family: "monospace"
                font.pixelSize: 12
                font.bold: line.thread
            }
        }
    }

    Toast {
        id: toast

        objectName: "profilerToast"
    }
}
