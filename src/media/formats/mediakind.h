// SPDX-License-Identifier: BSD-3-Clause

#ifndef MEDIAKIND_H
#define MEDIAKIND_H

#include <qqmlregistration.h>

#include <QObject>
#include <QString>
#include <QStringList>

namespace owl::media::formats {

/**
 * What the app does with a file, by its MIME type: plays videos and audio
 * (WebM's VP8, VP9 and AV1 too, which Qt's FFmpeg decodes through the phone's
 * MediaCodec), shows pictures (every format Qt's image readers take: GIF,
 * WebP and AVIF animated or not, SVG animated too, JPEG, PNG, BMP, TIFF…).
 */
enum class MediaKind { kNone, kVideo, kAudio, kImage };

/** By MIME type name, such as "video/mp4" or a provider's "image/webp". */
MediaKind mediaKindOfType(const QString& mime_type);
/** By file name, from its extension. */
MediaKind mediaKindOf(const QString& file_name);
/**
 * Whether a picture of this name moves (GIF, WebP, AVIF), shown frame by
 * frame.
 */
bool isAnimatedImage(const QString& file_name);
/**
 * Whether it is drawn, not decoded (SVG): shown by QtQuick.VectorImage, which
 * plays its animations.
 */
bool isVectorImage(const QString& file_name);
/** "*.mp4", "*.gif", ...: every extension of a kind other than kNone. */
QStringList mediaNameFilters();

/**
 * How large a decoded picture Qt's image readers take, in MB. Qt's own limit
 * is 256, and its PNG reader decodes the whole picture even for a strip of it
 * (an Image's sourceClipRect) or a thumbnail (setScaledSize).
 */
inline constexpr int kPictureLimitMb = 1024;

/**
 * Lets Qt's image readers decode pictures up to kPictureLimitMb (the user,
 * 2026-12-20: "uma tirinha nao caregou por causa desse limite": a strip of
 * 3512 x 28063 pixels, 394 MB decoded). Once, before the first picture.
 */
void allowLargePictures();

/**
 * What the lists' "kind" role holds, for QML: kind === ItemKind.Video, an
 * integer comparison the QML compiler checks (a mistyped name fails
 * qmllint), where until 2026-10-25 every frame compared the strings "video",
 * "audio" and "image", from three copies of the same switch.
 */
namespace ItemKind {
Q_NAMESPACE
QML_ELEMENT
/** Not kVideo: QML only reaches enum values that start with a capital. */
enum Kind { None, Video, Audio, Image, Link, Folder };
Q_ENUM_NS(Kind)
}  // namespace ItemKind

/**
 * A source's kind as the lists show it. One with no media kind is a page
 * link (YouTube…) or a stream with no media extension.
 */
constexpr ItemKind::Kind itemKindOf(MediaKind kind) {
  switch (kind) {
    case MediaKind::kVideo:
      return ItemKind::Video;
    case MediaKind::kAudio:
      return ItemKind::Audio;
    case MediaKind::kImage:
      return ItemKind::Image;
    case MediaKind::kNone:
      break;
  }
  return ItemKind::Link;
}
static_assert(itemKindOf(MediaKind::kVideo) == ItemKind::Video);
static_assert(itemKindOf(MediaKind::kNone) == ItemKind::Link);

}  // namespace owl::media::formats

#endif  // MEDIAKIND_H
