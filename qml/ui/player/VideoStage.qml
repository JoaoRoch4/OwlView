// SPDX-License-Identifier: BSD-3-Clause

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Window
import QtMultimedia
import Config
import io.qt.filenameprovider

// The video's frame on screen (Main.qml's videoOutput, split out of it on
// 2026-11-20 at the user's request): the video, or the picture in its place,
// inside it, zoomed by a pinch (PinchZoom) and clipped to it, and a long
// picture in the comic view. The gestures over it are Main.qml's, put in it
// there: under the pinch and the comic view (z: 1), which let one finger
// through to them.
Item {
    id: root

    // What plays, and the picture on show.
    required property PlayerSession player
    // A picture entry on show, in place of the video.
    property bool showingImage: false
    property bool fullScreen: false
    // Something opaque lies over the whole of it (Home): nothing here is
    // drawn. A video that went on under Home had the window, the list and
    // its glass drawn again at each of its frames (2026-12-22: 12 s of CPU
    // in 4 s, against 40 ms on a still Home).
    property bool covered: false
    // Nothing around it: the small window (picture-in-picture).
    property bool alone: false
    // The frame a finger that drags the video along is at (SeekPreview).
    property url dragFrame
    // The video's surface, for the MediaPlayer's videoOutput.
    readonly property alias surface: videoSurface
    // Where the video itself is, without its bars, in the player's own
    // coordinates.
    readonly property rect videoRect: Qt.rect(root.x + around.shownX + videoSurface.x + videoSurface.contentRect.x,
                                              root.y + around.shownY + videoSurface.y + videoSurface.contentRect.y,
                                              videoSurface.contentRect.width, videoSurface.contentRect.height)
    // The animated picture, for a tap to hold it still.
    readonly property alias moving: movingPicture
    // The strip of what is around, glued to it (StageStrip), for the gestures.
    readonly property alias strip: around
    // The pinch (zoomed, pan, reset), for the gestures.
    readonly property alias zoom: pinch

    // The comic view's tap and swipes.
    signal comicTapped()
    signal comicNext()
    signal comicPrevious()
    // The strip stopped on this row of the queue: to be played.
    signal rowChosen(int row)

    clip: pinch.zoomed || around.enabled

    StageStrip {
        id: around

        queue: root.player.queue
        enabled: Preferences.swipePages && !root.covered && !root.alone
        locked: pinch.zoomed
        width: root.width
        height: root.height
        shownAspect: !root.showingImage ? root.player.videoAspect
                   : root.player.imageSize.height > 0
                     ? root.player.imageSize.width / root.player.imageSize.height : 0
        seeks: !root.showingImage
        deceleration: Config.flickDeceleration
        topSpeed: Config.flickVelocity
        onChosen: (row) => root.rowChosen(row)
        onSettlingChanged: {
            if (around.settling)
                running.restart()
            else
                running.stop()
        }
    }

    // Let go, the strip runs on and stops: a constant deceleration.
    NumberAnimation {
        id: running

        target: around
        property: "along"
        to: around.goal
        duration: around.settleMs
        easing.type: Easing.OutQuad
        onFinished: around.arrive()
    }

    // What fills the frame (2026-11-28, VideoAspect, C++): Automatic as
    // Settings → Playback says (in full screen a video of nearly the
    // screen's shape fills it, cropping a sliver: 2560x1080 on this phone
    // loses 6 % of its width), or what the paused video's menu chose.
    readonly property VideoAspect aspect: VideoAspect {
        frame: Qt.size(root.width, root.height)
        videoAspect: root.player.videoAspect
        fullScreen: root.fullScreen
        fullScreenFill: Preferences.fullScreenFill
        picture: root.showingImage
    }

    // The video and the pictures, zoomed together: scaled about the
    // frame's top left, then moved (PinchZoom keeps the two so the zoomed
    // content always covers the frame).
    Item {
        id: content

        objectName: "stageContent"
        anchors.fill: parent
        visible: !root.covered
        transform: [
            Scale {
                xScale: pinch.zoom
                yScale: pinch.zoom
            },
            Translate {
                x: pinch.offsetX
                y: pinch.offsetY
            }
        ]

        StripPages {
            objectName: "stripPages"
            strip: around
        }

        // What is on show, in its place in the strip.
        Item {
            id: shown

            objectName: "stageShown"
            x: around.shownX
            y: around.shownY
            width: root.width
            height: root.height

            VideoOutput {
                id: videoSurface

                // The whole frame, or a shape's box in its middle (21:9…).
                x: root.aspect.box.x
                y: root.aspect.box.y
                width: root.aspect.box.width
                height: root.aspect.box.height
                // Zoomed to cover it, or whole; never stretched.
                fillMode: root.aspect.crops ? VideoOutput.PreserveAspectCrop
                                            : VideoOutput.PreserveAspectFit
            }

            // A chosen video's thumbnail until its first frame (VideoCover):
            // the next video's picture at the swipe, not black.
            StageCover {
                x: root.aspect.box.x
                y: root.aspect.box.y
                width: root.aspect.box.width
                height: root.aspect.box.height
                visible: !root.showingImage && status === Image.Ready
                source: root.player.cover.source
            }

            // While a finger drags the video along, the frame it is at (the user,
            // 2026-12-24: "quando você arrasta o vídeo, a imagem não atualiza"):
            // the player's own frames came too late to be seen.
            Image {
                objectName: "dragFrame"
                x: root.aspect.box.x
                y: root.aspect.box.y
                width: root.aspect.box.width
                height: root.aspect.box.height
                visible: status === Image.Ready
                source: root.dragFrame
                cache: false
                fillMode: root.aspect.crops ? Image.PreserveAspectCrop : Image.PreserveAspectFit
            }

            // A long one is the comic view's (ComicView, below), in strips.
            StagePicture {
                anchors.fill: parent
                visible: root.showingImage && !root.player.imageAnimated && !root.player.imageVector
                         && !root.player.imageLong
                source: root.player.imageAnimated || root.player.imageVector || root.player.imageLong
                        ? "" : root.player.image
            }

            // The pictures and covers around this one, decoded ahead of a swipe
            // (Neighbours), the size of the picture above.
            Preloader {
                anchors.fill: parent
                neighbours: root.player.neighbours
            }

            // Zoomed in, the picture again at three times the screen's pixels,
            // over the first once decoded: sharp up close, and loaded only
            // then (a camera photo in full would be tens of MB).
            Image {
                anchors.fill: parent
                visible: pinch.zoom > 1.5 && status === Image.Ready
                source: pinch.zoom > 1.5 && !root.player.imageAnimated && !root.player.imageVector
                        && !root.player.imageLong ? root.player.image : ""
                fillMode: Image.PreserveAspectFit
                asynchronous: true
                autoTransform: true
                sourceSize.width: width * Screen.devicePixelRatio * 3
                sourceSize.height: height * Screen.devicePixelRatio * 3
            }

            MovingPicture {
                id: movingPicture

                anchors.fill: parent
                visible: root.player.imageAnimated
                source: root.player.imageAnimated ? root.player.image : ""
            }

            // An SVG (VectorPicture.qml), loaded only while one shows.
            Loader {
                id: vectorPicture

                anchors.fill: parent
                active: root.player.imageVector
                source: "VectorPicture.qml"
            }
            Binding {
                target: vectorPicture.item
                property: "source"
                value: root.player.image
                when: vectorPicture.status === Loader.Ready
            }
        }
    }

    // `blur on`: over all of the above, under the gestures and their badges.
    BlurVeil {
        objectName: "stageVeil"
        anchors.fill: parent
        backdrop: content
        idle: root.covered
    }

    // Over the gestures: one finger passes through to them, a second one
    // makes a pinch.
    PinchZoom {
        id: pinch

        z: 1
        anchors.fill: parent
    }

    // A long picture (a webtoon's strip) at the screen's width, to scroll
    // down; over the gestures, which it does itself (a tap, swipes).
    Loader {
        id: comic

        z: 1
        anchors.fill: parent
        // Within the strip it is one more of it (LongPicture).
        active: root.player.imageLong && !around.enabled
        sourceComponent: ComicView {
            source: root.player.image
            imageSize: root.player.imageSize
            // A picture: shown or hidden controls, wherever it falls.
            onTapped: root.comicTapped()
            onSwipedNext: root.comicNext()
            onSwipedPrevious: root.comicPrevious()
        }
    }

    // Its own, over it; a finger goes through.
    BlurVeil {
        objectName: "comicVeil"
        z: 1
        anchors.fill: parent
        backdrop: comic
        idle: root.covered || !comic.active
    }
}
