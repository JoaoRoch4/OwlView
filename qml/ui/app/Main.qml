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
    // The app's name (the user's, 2026-11-28: "o nome do app agora é
    // OwlView"), a name, not translated; main.cpp's display name too.
    title: "OwlView"
    // The controls' Material style follows the app's theme and its accent.
    Material.theme: Config.activeTheme === Config.Theme.Dark ? Material.Dark : Material.Light
    Material.accent: Config.highlightColor
    Material.foreground: Config.secondaryColor
    // The content over the whole window: since Qt 6.9 an ApplicationWindow
    // pads it by the window's safe area unless told otherwise, and in the
    // whole app on the whole screen that is the camera's cutout, a band
    // kept with the system bars hidden (the user, 2026-11-28: "esconde os
    // símbolos mas continua cortado"). Each screen keeps its own room
    // (SafeArea × Preferences.screenRoom: none while immersive).
    topPadding: 0
    bottomPadding: 0
    leftPadding: 0
    rightPadding: 0

    // A URL to play (the command line, or another app's "Open with").
    required property url source
    // --browse (a developer option): the file browser opens at start.
    required property bool browse

    UiMain {
        id: ui

        anchors.fill: parent
        // Android's Back reaches it (BackScope) only with the focus.
        focus: true
        window: root
        source: root.source
        browse: root.browse
    }
}
