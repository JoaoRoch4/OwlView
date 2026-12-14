// SPDX-License-Identifier: BSD-3-Clause

#include "documents.h"

#include <QByteArray>
#include <QFile>
#include <QStringList>

#ifdef Q_OS_ANDROID
#include <QCoreApplication>
#include <QJniEnvironment>
#include <QJniObject>
#include <QMimeDatabase>
#endif

namespace owl::storage::documents {
namespace {

/** A local file's path, or the content:// URI as QFile takes it. */
QString fileNameOf(const QUrl& url) {
  return url.isLocalFile() ? url.toLocalFile()
                           : url.toString(QUrl::FullyEncoded);
}

#ifdef Q_OS_ANDROID

QJniObject resolver() {
  return QJniObject(QNativeInterface::QAndroidApplication::context().object())
      .callObjectMethod("getContentResolver",
                        "()Landroid/content/ContentResolver;");
}

QJniObject uriOf(const QUrl& url) {
  return QJniObject::callStaticObjectMethod(
      "android/net/Uri", "parse", "(Ljava/lang/String;)Landroid/net/Uri;",
      QJniObject::fromString(url.toString(QUrl::FullyEncoded))
          .object<jstring>());
}

#endif

}  // namespace

TreeDocument treeDocumentOf(const QUrl& url) {
  TreeDocument result;
  if (url.scheme() != QLatin1String("content")) return result;
  const QStringList parts =
      url.path(QUrl::FullyEncoded).split(u'/', Qt::SkipEmptyParts);
  if (parts.size() < 2 || parts.at(0) != QLatin1String("tree")) return result;
  result.authority = url.host();
  result.tree = QUrl::fromPercentEncoding(parts.at(1).toUtf8());
  result.document =
      parts.size() >= 4 && parts.at(2) == QLatin1String("document")
          ? QUrl::fromPercentEncoding(parts.at(3).toUtf8())
          : result.tree;
  return result;
}

QUrl treeDocumentUrl(const QString& authority, const QString& tree,
                     const QString& document) {
  const auto encoded = [](const QString& id) {
    return QString::fromLatin1(QUrl::toPercentEncoding(id));
  };
  return QUrl(QStringLiteral("content://%1/tree/%2/document/%3")
                  .arg(authority, encoded(tree), encoded(document)),
              QUrl::StrictMode);
}

QUrl parentOf(const QUrl& url) {
  const TreeDocument at = treeDocumentOf(url);
  if (!at.valid() || at.isRoot()) return QUrl();
  const qsizetype slash = at.document.lastIndexOf(u'/');
  if (slash <= 0) return QUrl();
  const QString parent = at.document.left(slash);
  if (!parent.startsWith(at.tree)) return QUrl();
  return treeDocumentUrl(at.authority, at.tree, parent);
}

QUrl create(const QUrl& folder, const QString& name) {
#ifdef Q_OS_ANDROID
  QJniEnvironment env;
  const QString type = QMimeDatabase()
                           .mimeTypeForFile(name, QMimeDatabase::MatchExtension)
                           .name();
  const QJniObject made = QJniObject::callStaticObjectMethod(
      "android/provider/DocumentsContract", "createDocument",
      "(Landroid/content/ContentResolver;Landroid/net/Uri;Ljava/lang/String;"
      "Ljava/lang/String;)Landroid/net/Uri;",
      resolver().object(), uriOf(folder).object(),
      QJniObject::fromString(type).object<jstring>(),
      QJniObject::fromString(name).object<jstring>());
  if (env.checkAndClearExceptions() || !made.isValid()) return QUrl();
  // As the browser lists it: the same encoding as treeDocumentUrl's.
  const TreeDocument at = treeDocumentOf(QUrl(made.toString()));
  return at.valid() ? urlOf(at) : QUrl();
#else
  Q_UNUSED(folder)
  Q_UNUSED(name)
  return QUrl();
#endif
}

bool remove(const QUrl& url) {
#ifdef Q_OS_ANDROID
  QJniEnvironment env;
  const bool removed = QJniObject::callStaticMethod<jboolean>(
      "android/provider/DocumentsContract", "deleteDocument",
      "(Landroid/content/ContentResolver;Landroid/net/Uri;)Z",
      resolver().object(), uriOf(url).object());
  return !env.checkAndClearExceptions() && removed;
#else
  Q_UNUSED(url)
  return false;
#endif
}

bool copyFile(const QUrl& from, const QUrl& to) {
  QFile in(fileNameOf(from));
  QFile out(fileNameOf(to));
  if (!in.open(QIODevice::ReadOnly) ||
      !out.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
    return false;
  }
  constexpr qint64 kChunk = 1 << 20;
  while (!in.atEnd()) {
    const QByteArray chunk = in.read(kChunk);
    if (chunk.isEmpty() || out.write(chunk) != chunk.size()) return false;
  }
  // Writes are buffered: a full disk only shows when they reach the file.
  // A cut deletes the source on true, so a short copy must say false.
  if (in.error() != QFile::NoError || !out.flush()) return false;
  out.close();  // close() flushes again and keeps its error in error().
  return out.error() == QFile::NoError;
}

}  // namespace owl::storage::documents
