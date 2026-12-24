// SPDX-License-Identifier: BSD-3-Clause

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts
import Config
import io.qt.filenameprovider

// What to do with the files ticked (Selection, by each thumbnail's PickBox):
// how many, all of the list, and FileActions' actions for many: the ones with
// an icon as buttons, the rest behind the ⋮. Floats over the lists' foot
// while something is ticked.
Item {
    id: root

    required property FileActions fileActions
    // The window's content, blurred under the glass.
    property Item backdrop: null
    // A list with files is on show.
    property bool offered: true

    readonly property list<fileAction> actions: root.fileActions.actionsForMany(Selection.sources)

    // Every file of the list on show, to be ticked too.
    signal allAsked()

    function choose(action: fileAction): void {
        if (action.ask === "confirm") {
            confirm.action = action
            confirm.open()
        } else {
            root.run(action.key)
        }
    }

    // Then nothing stays ticked: thousands leaving one by one, as their files
    // go, would ask for the actions again each time.
    function run(key: string): void {
        root.fileActions.runMany(key, Selection.sources)
        Selection.clear()
    }

    visible: Selection.active && root.offered
    implicitHeight: 52

    GlassSurface {
        anchors.fill: parent
        draw: DrawControls {
            floating: true
        }
        backdrop: root.backdrop
    }

    // A tap between the buttons goes no further.
    MouseArea {
        anchors.fill: parent
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 4
        anchors.rightMargin: 4
        spacing: 0

        CircleButton {
            objectName: "selectionClear"
            source: "../icons/x.svg"
            Accessible.name: qsTr("Clear the selection")
            onClicked: Selection.clear()
        }

        Label {
            objectName: "selectionCount"
            Layout.fillWidth: true
            text: qsTr("%n selected", "", Selection.count)
            color: BodyText.color
            font: BodyText.font
            elide: Text.ElideRight
        }

        CircleButton {
            objectName: "selectionAll"
            Layout.preferredWidth: 40
            source: "../icons/checks.svg"
            Accessible.name: qsTr("Select all")
            onClicked: root.allAsked()
        }

        Repeater {
            model: root.actions

            CircleButton {
                id: button

                required property fileAction modelData

                objectName: "selection-" + modelData.key
                Layout.preferredWidth: visible ? 40 : 0
                visible: modelData.icon !== ""
                source: modelData.icon !== "" ? "../icons/" + modelData.icon + ".svg" : ""
                Accessible.name: modelData.text
                onClicked: root.choose(button.modelData)
            }
        }

        CircleButton {
            id: more

            objectName: "selectionMore"
            Layout.preferredWidth: 40
            source: "../icons/more_vert.svg"
            Accessible.name: qsTr("More")
            onClicked: moreMenu.popup(more, 0, -moreMenu.height)
        }
    }

    SmoothMenu {
        id: moreMenu

        objectName: "selectionMenu"
        margins: 8

        Repeater {
            model: root.actions

            MenuItem {
                id: item

                required property fileAction modelData

                objectName: "selection-" + modelData.key
                visible: modelData.icon === ""
                height: visible ? implicitHeight : 0
                text: modelData.text
                Material.foreground: modelData.danger ? Config.errorColor : Config.secondaryColor
                onTriggered: root.choose(item.modelData)
            }
        }
    }

    ConfirmDialog {
        id: confirm

        property fileAction action

        objectName: "selectionConfirm"
        question: confirm.action.question
        confirmText: confirm.action.text
        onConfirmed: root.run(confirm.action.key)
    }

    // The files ticked follow what a held item's menu does to one.
    Connections {
        target: root.fileActions

        function onRemoved(url: url): void {
            Selection.remove(url)
        }

        function onMoved(from: url, to: url): void {
            Selection.move(from, to)
        }
    }
}
