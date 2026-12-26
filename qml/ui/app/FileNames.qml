// SPDX-License-Identifier: BSD-3-Clause

pragma Singleton
import QtQuick
import io.qt.filenameprovider

// A file's name as the screen shows it: itself or, with `blur on`
// (Preferences.blurThumbs), emoji in its place (EmojiNames, C++). Every
// text that is a file's name asks here, and a binding that does follows the
// switch. What the app does with a name (searching, renaming, copying it)
// keeps the real one.
QtObject {
    // Which part of one too long for its line goes: with emoji the middle,
    // so that the extension at the end always shows.
    readonly property int elide: Preferences.blurThumbs ? Text.ElideMiddle : Text.ElideRight

    function shown(name: string): string {
        return Preferences.blurThumbs ? EmojiNames.of(name) : name
    }

    // One of the info window's values on the file source: its title, or a
    // text with the file's name in it, such as its path.
    function inInfo(value: string, title: string, source: url): string {
        if (!Preferences.blurThumbs)
            return value
        return value === title ? EmojiNames.of(value) : EmojiNames.inPath(value, source)
    }
}
