// SPDX-License-Identifier: BSD-3-Clause

#ifndef STL_FILEINFO_FILEINFOWINDOWMODEL_H
#define STL_FILEINFO_FILEINFOWINDOWMODEL_H

#include <optional>

#include "stl/fileinfo/field.h"
#include "stl/fileinfo/file.h"

namespace stl::fileinfo {

/**
 * The info window of any file (the user's interface, 2026-12-08): the
 * header and the File section. Each Show*() shows its field only when the
 * file has it, and each section opens only when one of its fields is there
 * (HasXxx() and ShowXxxIfHave(), a Template Method). A UI implements the
 * three hooks (BeginSection, EndSection, ShowField) and words and formats
 * each field itself; it may override any Show*() to draw it otherwise.
 */
class FileInfoWindowModel {
 public:
  explicit FileInfoWindowModel(FileInfoData file);
  // Virtual dtor: deleting a derived object through a base pointer
  // (ex.: std::unique_ptr<FileInfoWindowModel>) is UB without it.
  virtual ~FileInfoWindowModel() = default;

  FileInfoWindowModel(const FileInfoWindowModel&) = delete;
  FileInfoWindowModel& operator=(const FileInfoWindowModel&) = delete;

  /** Every section the file has, in order; the number of fields shown. */
  virtual int Show();

  virtual void ShowTitle();
  virtual void ShowSubTitle();
  virtual void ShowOrigin();
  virtual void ShowType();
  virtual void ShowFileType();
  virtual void ShowFileExtension();

  // The File section (the user, 2026-12-08: size, folder, path and the
  // modification date stay; hidden only when it is).
  virtual void ShowCreatedDate();
  virtual void ShowModDate();
  virtual void ShowLastAccessDate();
  virtual void ShowSize();
  virtual void ShowFolder();
  virtual void ShowPath();
  virtual void ShowHidden();

  [[nodiscard]] virtual bool HasFileSection() const;
  /** The File section, when it has a field (Template Method). */
  void ShowFileSectionIfHave();

  /** What the file is; a media model says its own. */
  [[nodiscard]] virtual Kind kind() const { return Kind::kFile; }

 protected:
  /** The UI opens a section: its title, a group. */
  virtual void BeginSection(Section section) = 0;
  virtual void EndSection() = 0;
  /** The UI shows one field: its label, and value worded and formatted. */
  virtual void ShowField(Field field, const FieldValue& value) = 0;

  /** Shows field with value's value when value is set; counts it. */
  template <typename T>
  void ShowIfSet(Field field, const std::optional<T>& value) {
    if (value) ShowValue(field, FieldValue(*value));
  }
  /** Shows a field that is there; counts it. */
  void ShowValue(Field field, const FieldValue& value);

  /** The header: the title and the chips, always first. */
  void ShowHeader();

  [[nodiscard]] const FileInfoData& file() const { return file_; }
  /** Fields shown by this Show(). */
  [[nodiscard]] int shown() const { return shown_; }
  void resetShown() { shown_ = 0; }

 private:
  FileInfoData file_;
  int shown_ = 0;
};

}  // namespace stl::fileinfo

#endif  // STL_FILEINFO_FILEINFOWINDOWMODEL_H
