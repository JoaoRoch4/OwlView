// SPDX-License-Identifier: BSD-3-Clause

#include "foldermedia.h"

#include <QDirListing>
#include <QStringList>
#include <algorithm>
#include <utility>

#include "mediakind.h"
#include "owl/external/qt/core/naturalorder.h"

#ifdef Q_OS_ANDROID
#include <QCoreApplication>
#include <QJniEnvironment>
#include <QJniObject>
#endif

namespace owl::storage {

namespace {

namespace qcore = owl::external::qt::core;

#ifdef Q_OS_ANDROID
/**
 * Adds the videos, audio files and pictures directly in a content:// tree
 * (the folder picker's) to found, by name, in one query to its provider; false
 * if folder isn't a tree or the query fails. QDirListing would do as well, but
 * Qt's content engine asks the provider again for each file's name, type and
 * permissions: a folder of 100 videos took over 17 s, with nothing to see.
 */
bool listTree(const QUrl& folder, QList<std::pair<QString, QUrl>>& found) {
  QJniEnvironment env;
  const char* const kContract = "android/provider/DocumentsContract";
  const QJniObject tree = QJniObject::callStaticObjectMethod(
      "android/net/Uri", "parse", "(Ljava/lang/String;)Landroid/net/Uri;",
      QJniObject::fromString(folder.toString(QUrl::FullyEncoded))
          .object<jstring>());
  const bool is_tree =
      tree.isValid() &&
      QJniObject::callStaticMethod<jboolean>(
          kContract, "isTreeUri", "(Landroid/net/Uri;)Z", tree.object());
  if (env.checkAndClearExceptions() || !is_tree) return false;
  // A folder inside the tree (the file browser's) names its document; the
  // picker's tree itself only its root.
  const bool inside =
      folder.path(QUrl::FullyEncoded).contains(QLatin1String("/document/"));
  const QJniObject root_id = QJniObject::callStaticObjectMethod(
      kContract, inside ? "getDocumentId" : "getTreeDocumentId",
      "(Landroid/net/Uri;)Ljava/lang/String;", tree.object());
  const QJniObject children = QJniObject::callStaticObjectMethod(
      kContract, "buildChildDocumentsUriUsingTree",
      "(Landroid/net/Uri;Ljava/lang/String;)Landroid/net/Uri;", tree.object(),
      root_id.object<jstring>());
  if (env.checkAndClearExceptions() || !children.isValid()) return false;

  // DocumentsContract.Document's COLUMN_DOCUMENT_ID, COLUMN_DISPLAY_NAME and
  // COLUMN_MIME_TYPE.
  const QStringList names{QStringLiteral("document_id"),
                          QStringLiteral("_display_name"),
                          QStringLiteral("mime_type")};
  const jobjectArray columns =
      env->NewObjectArray(static_cast<jsize>(names.size()),
                          env.findClass("java/lang/String"), nullptr);
  for (jsize i = 0; i < names.size(); ++i) {
    env->SetObjectArrayElement(
        columns, i, QJniObject::fromString(names.at(i)).object<jstring>());
  }
  const QJniObject resolver =
      QJniObject(QNativeInterface::QAndroidApplication::context().object())
          .callObjectMethod("getContentResolver",
                            "()Landroid/content/ContentResolver;");
  const QJniObject cursor = resolver.callObjectMethod(
      "query",
      "(Landroid/net/Uri;[Ljava/lang/String;Ljava/lang/String;"
      "[Ljava/lang/String;Ljava/lang/String;)Landroid/database/Cursor;",
      children.object(), columns, static_cast<jstring>(nullptr),
      static_cast<jobjectArray>(nullptr), static_cast<jstring>(nullptr));
  env->DeleteLocalRef(columns);
  if (env.checkAndClearExceptions() || !cursor.isValid()) return false;

  const auto column = [&cursor](jint index) {
    return cursor.callObjectMethod("getString", "(I)Ljava/lang/String;", index)
        .toString();
  };
  while (cursor.callMethod<jboolean>("moveToNext")) {
    const QString name = column(1);
    // Some providers only say application/octet-stream.
    if (owl::media::formats::mediaKindOfType(column(2)) ==
            owl::media::formats::MediaKind::kNone &&
        owl::media::formats::mediaKindOf(name) ==
            owl::media::formats::MediaKind::kNone) {
      continue;
    }
    const QJniObject document = QJniObject::callStaticObjectMethod(
        kContract, "buildDocumentUriUsingTree",
        "(Landroid/net/Uri;Ljava/lang/String;)Landroid/net/Uri;", tree.object(),
        QJniObject::fromString(column(0)).object<jstring>());
    found.append({name, QUrl(document.toString())});
  }
  cursor.callMethod<void>("close");
  return !env.checkAndClearExceptions();
}
#endif

}  // namespace

QList<QUrl> mediaInFolder(const QUrl& folder) {
  QList<std::pair<QString, QUrl>> found;
#ifdef Q_OS_ANDROID
  const bool listed = listTree(folder, found);
#else
  const bool listed = false;
#endif
  if (!listed) {
    found.clear();
    const QString root =
        folder.isLocalFile() ? folder.toLocalFile() : folder.toString();
    for (const QDirListing::DirEntry& entry :
         QDirListing(root, QDirListing::IteratorFlag::FilesOnly)) {
      const QString name = entry.fileName();
      if (owl::media::formats::mediaKindOf(name) ==
          owl::media::formats::MediaKind::kNone) {
        continue;
      }
      const QString path = entry.filePath();
      found.append({name, path.startsWith(QLatin1String("content:"))
                              ? QUrl(path)
                              : QUrl::fromLocalFile(path)});
    }
  }
  std::ranges::sort(found, [](const auto& a, const auto& b) {
    return qcore::naturalLess(a.first, b.first);
  });
  QList<QUrl> sources;
  sources.reserve(found.size());
  for (const auto& item : std::as_const(found)) sources.append(item.second);
  return sources;
}

}  // namespace owl::storage
