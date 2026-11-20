// Copyright (C) 2023 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR BSD-3-Clause

import QtQuick
import QtQuick.Window
import QtQuick.Controls.Material
import Config

// The app's window, and only the basics (the user's request of 2026-11-20:
// "o main.qml faz só o básico e chama um ui_main para coordenar"): its
// size, color, title and theme, what main.cpp hands it, and Android's
// Back. UiMain makes and coordinates everything on it.
ApplicationWindow {
    id: root

    width: 1200
    height: 780
    minimumHeight: 460
    // A phone's width, so Termux:X11 (360 dp wide) shows the phone's layout;
    // Android ignores it.
    minimumWidth: 360
    visible: true
    // Very dark grey in full screen too, never OLED black (the user's call).
    color: Config.mainColor
    title: qsTr("Multimedia Player")
    // The controls' Material style follows the app's theme and its accent.
    Material.theme: Config.activeTheme === Config.Theme.Dark ? Material.Dark : Material.Light
    Material.accent: Config.highlightColor
    Material.foreground: Config.secondaryColor

    // A URL to play (the command line, or another app's "Open with").
    required property url source
    // --browse (a developer option): the file browser opens at start.
    required property bool browse

    // Android's Back closes the window unless UiMain takes it.
    onClosing: (close) => {
        if (Qt.platform.os === "android" && ui.back())
            close.accepted = false
    }

    UiMain {
        id: ui

        anchors.fill: parent
        window: root
        source: root.source
        browse: root.browse
    }
}
