// SPDX-License-Identifier: BSD-3-Clause

#ifndef OWL_H
#define OWL_H

/**
 * @file
 * The names main.cpp uses, each as owl::Name. main.cpp alone stays in the
 * global namespace, and writes owl:: before each of the app's names (the
 * user, 2026-12-03: "usa owl:: no main"), with no using-directive; this
 * header lists exactly those names, each brought from its category by a
 * using-declaration (a class, or a free function, whose prototype it
 * repeats: a different one in its header is an overload nobody defines,
 * and the link fails) or an alias (a namespace). It declares nothing else:
 * main.cpp includes the headers that define them. A name main.cpp starts or
 * stops using comes in or out here too.
 */
#include <QList>
#include <QString>

namespace owl {

namespace core {
struct DevOptions;
class Preferences;
namespace appversion {}
namespace applog {}
namespace logfile {}
}  // namespace core

namespace android::app {
class OpenWith;
}  // namespace android::app

namespace android::screen {
class FrameHint;
void applyImmersive(bool on);
}  // namespace android::screen

namespace media::images {
class StripProvider;
class StripReader;
}  // namespace media::images

namespace media::playback {
void applySoundBoost(double decibels);
}  // namespace media::playback

namespace media::thumbs {
class SeekProvider;
class ThumbProvider;
class ThumbService;
}  // namespace media::thumbs

namespace storage {
class FileBrowser;
}  // namespace storage

namespace connection::gallery {
class BoardLogins;
}  // namespace connection::gallery

namespace jobs {
class TagScan;
}  // namespace jobs

namespace library::database {
class TagCache;
}  // namespace library::database

namespace library::post {
struct PostTag;
}  // namespace library::post

namespace library::database {
class MediaDb;
class MediaIndex;
QList<library::post::PostTag> readFileTags(const QString& path);
}  // namespace library::database

namespace presentation::style {
class DrawText;
}  // namespace presentation::style

namespace presentation::ui {
class AppTranslator;
}  // namespace presentation::ui

using connection::gallery::BoardLogins;
using core::DevOptions;
using core::Preferences;
using jobs::TagScan;
using library::database::TagCache;
namespace appversion = core::appversion;
namespace applog = core::applog;
namespace logfile = core::logfile;
using android::app::OpenWith;
using android::screen::applyImmersive;
using android::screen::FrameHint;
using library::database::MediaDb;
using library::database::MediaIndex;
using library::database::readFileTags;
using media::images::StripProvider;
using media::thumbs::SeekProvider;
using media::images::StripReader;
using media::playback::applySoundBoost;
using media::thumbs::ThumbProvider;
using media::thumbs::ThumbService;
using presentation::style::DrawText;
using presentation::ui::AppTranslator;
using storage::FileBrowser;

}  // namespace owl

#endif  // OWL_H
