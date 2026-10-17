// SPDX-License-Identifier: BSD-3-Clause

#ifndef JNICALL_H
#define JNICALL_H

#include <QtGlobal>

#ifdef Q_OS_ANDROID

#include <QByteArrayView>
#include <QJniEnvironment>
#include <QJniObject>
#include <QString>

// Java calls whose exception matters (yt-dlp's errors, a refused trash, no app
// to open a folder): QJniObject's own calls log a Java exception and clear it,
// so their caller can't tell why they failed.
namespace jni {

// The pending exception, cleared: its message, else its class
// ("android.content.ActivityNotFoundException"); empty when none is pending.
inline QString takeException(QJniEnvironment& env) {
  if (!env->ExceptionCheck()) return QString();
  const jthrowable thrown = env->ExceptionOccurred();
  env->ExceptionClear();
  const QJniObject exception = QJniObject::fromLocalRef(thrown);
  QString message =
      exception.callObjectMethod("getMessage", "()Ljava/lang/String;")
          .toString();
  if (message.isEmpty()) {
    message = exception.callObjectMethod("toString", "()Ljava/lang/String;")
                  .toString();
  }
  env.checkAndClearExceptions();
  return message.isEmpty() ? QStringLiteral("Java exception") : message;
}

// Calls object's method: its result for an object (none for a void method).
// If it throws, error gets takeException()'s text; else error is cleared.
template <typename... Args>
QJniObject call(const QJniObject& object, const char* name,
                const char* signature, QString& error, Args... args) {
  QJniEnvironment env;
  const jmethodID method =
      env.findMethod(object.objectClass(), name, signature);
  if (!method) {
    error = takeException(env);
    if (error.isEmpty()) error = QString::fromLatin1(name);
    return QJniObject();
  }
  jobject result = nullptr;
  if (QByteArrayView(signature).endsWith(")V")) {
    env->CallVoidMethod(object.object(), method, args...);
  } else {
    result = env->CallObjectMethod(object.object(), method, args...);
  }
  error = takeException(env);
  if (!error.isEmpty()) return QJniObject();
  return result ? QJniObject::fromLocalRef(result) : QJniObject();
}

// As call(), for a method that returns an int; -1 when it throws.
template <typename... Args>
jint callInt(const QJniObject& object, const char* name, const char* signature,
             QString& error, Args... args) {
  QJniEnvironment env;
  const jmethodID method =
      env.findMethod(object.objectClass(), name, signature);
  if (!method) {
    error = takeException(env);
    if (error.isEmpty()) error = QString::fromLatin1(name);
    return -1;
  }
  const jint result = env->CallIntMethod(object.object(), method, args...);
  error = takeException(env);
  return error.isEmpty() ? result : -1;
}

}  // namespace jni

#endif  // Q_OS_ANDROID

#endif  // JNICALL_H
