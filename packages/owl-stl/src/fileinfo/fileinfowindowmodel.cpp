// SPDX-License-Identifier: BSD-3-Clause

#include "stl/fileinfo/fileinfowindowmodel.h"

#include <utility>

#include "stl/fileinfo/mediainfowindowmodel.h"

namespace stl::fileinfo {

FileInfoWindowModel::FileInfoWindowModel(FileInfoData file)
    : file_(std::move(file)) {}

int FileInfoWindowModel::Show() {
  resetShown();
  ShowHeader();
  ShowFileSectionIfHave();
  return shown();
}

void FileInfoWindowModel::ShowHeader() {
  BeginSection(Section::kHeader);
  ShowTitle();
  ShowSubTitle();
  ShowType();
  ShowFileType();
  ShowFileExtension();
  EndSection();
}

void FileInfoWindowModel::ShowValue(Field field, const FieldValue& value) {
  ShowField(field, value);
  ++shown_;
}

void FileInfoWindowModel::ShowTitle() { ShowIfSet(Field::kTitle, file_.name); }

// A plain file has no subtitle: the header is its name and its chips.
void FileInfoWindowModel::ShowSubTitle() {}

void FileInfoWindowModel::ShowOrigin() {
  ShowIfSet(Field::kOrigin, file_.origin);
}

void FileInfoWindowModel::ShowType() { ShowValue(Field::kType, kind()); }

void FileInfoWindowModel::ShowFileType() {
  ShowIfSet(Field::kFileType, file_.fileType);
}

void FileInfoWindowModel::ShowFileExtension() {
  ShowIfSet(Field::kFileExtension, file_.extension);
}

void FileInfoWindowModel::ShowCreatedDate() {
  ShowIfSet(Field::kCreatedDate, file_.created);
}

void FileInfoWindowModel::ShowModDate() {
  ShowIfSet(Field::kModDate, file_.modified);
}

void FileInfoWindowModel::ShowLastAccessDate() {
  ShowIfSet(Field::kLastAccessDate, file_.accessed);
}

void FileInfoWindowModel::ShowSize() {
  if (file_.size)
    ShowValue(Field::kSize, static_cast<std::int64_t>(*file_.size));
}

void FileInfoWindowModel::ShowFolder() {
  ShowIfSet(Field::kFolder, file_.folder);
}

void FileInfoWindowModel::ShowPath() { ShowIfSet(Field::kPath, file_.path); }

void FileInfoWindowModel::ShowHidden() {
  // Only a hidden file says so: "Hidden: no" is no information.
  if (file_.hidden.value_or(false)) ShowValue(Field::kHidden, true);
}

bool FileInfoWindowModel::HasFileSection() const {
  return file_.origin || file_.created || file_.modified || file_.accessed ||
         file_.size || file_.folder || file_.path ||
         file_.hidden.value_or(false);
}

void FileInfoWindowModel::ShowFileSectionIfHave() {
  if (!HasFileSection()) return;
  BeginSection(Section::kFile);
  ShowOrigin();
  ShowSize();
  ShowFolder();
  ShowModDate();
  ShowCreatedDate();
  ShowLastAccessDate();
  ShowHidden();
  ShowPath();
  EndSection();
}

MediaInfoWindowModel::MediaInfoWindowModel(FileInfoData file,
                                           MediaInfoData media)
    : FileInfoWindowModel(std::move(file)), media_(std::move(media)) {}

void MediaInfoWindowModel::ShowTitle() {
  if (media_.title) {
    ShowValue(Field::kTitle, *media_.title);
  } else {
    FileInfoWindowModel::ShowTitle();
  }
}

void MediaInfoWindowModel::ShowSubTitle() {
  ShowIfSet(Field::kSubTitle, media_.subtitle);
}

void MediaInfoWindowModel::ShowCopyright() {
  ShowIfSet(Field::kCopyright, media_.copyright);
}

void MediaInfoWindowModel::ShowRating() {
  // 0 is "no rating" in every format that has one: never shown.
  if (media_.rating && *media_.rating > 0) {
    ShowValue(Field::kRating, static_cast<std::int64_t>(*media_.rating));
  }
}

void MediaInfoWindowModel::ShowColorLabel() {
  ShowIfSet(Field::kColorLabel, media_.colorLabel);
}

void MediaInfoWindowModel::ShowCreatorTool() {
  ShowIfSet(Field::kCreatorTool, media_.creatorTool);
}

bool MediaInfoWindowModel::HasComment() const {
  return media_.comment.has_value();
}

bool MediaInfoWindowModel::HasTags() const { return !media_.tags.empty(); }

void MediaInfoWindowModel::ShowComment() {
  ShowIfSet(Field::kComment, media_.comment);
}

void MediaInfoWindowModel::ShowTagsSubMenu() {
  ShowValue(Field::kTags, &media_.tags);
}

/**
 * Shows the comment section only when the media has one. Template Method:
 * the decision flow lives here, while the check (HasComment) and the
 * drawing (ShowComment) are the concrete window's.
 */
void MediaInfoWindowModel::ShowCommentIfHave() {
  if (!HasComment()) return;
  BeginSection(Section::kComment);
  ShowComment();
  EndSection();
}

/**
 * Shows the tags only when the media has tags: the same Template Method as
 * ShowCommentIfHave.
 */
void MediaInfoWindowModel::ShowTagsSubMenuIfHave() {
  if (!HasTags()) return;
  BeginSection(Section::kTags);
  ShowTagsSubMenu();
  EndSection();
}

}  // namespace stl::fileinfo
