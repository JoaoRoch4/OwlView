// SPDX-License-Identifier: BSD-3-Clause

#ifndef JNICALL_H
#define JNICALL_H

#include <QtGlobal>

#ifdef Q_OS_ANDROID

#include <QByteArrayView>
#include <QJniEnvironment>
#include <QJniObject>
#include <QString>

#include "applogcalls.h"

/**
 * @file
 * Java calls whose exception matters (yt-dlp's errors, a refused trash, no app
 * to open a folder): QJniObject's own calls log a Java exception and clear it,
 * so their caller can't tell why they failed.
 */
namespace owl::android::jni {

/**
 * exception's causes, each with the line that threw it: " <- cause at frame"
 * for each; empty without one.
 */
inline QString causesOf(QJniEnvironment& env, const QJniObject& exception) {
  QString causes;
  QJniObject cause =
      exception.callObjectMethod("getCause", "()Ljava/lang/Throwable;");
  for (int depth = 0; cause.isValid() && depth < 5; ++depth) {
    causes += QStringLiteral(" <- ") + cause.toString();
    const QJniObject frames = cause.callObjectMethod(
        "getStackTrace", "()[Ljava/lang/StackTraceElement;");
    if (frames.isValid() &&
        env->GetArrayLength(frames.object<jobjectArray>()) > 0) {
      causes += QStringLiteral(" at ") +
                QJniObject::fromLocalRef(env->GetObjectArrayElement(
                                             frames.object<jobjectArray>(), 0))
                    .toString();
    }
    cause = cause.callObjectMethod("getCause", "()Ljava/lang/Throwable;");
  }
  env.checkAndClearExceptions();
  return causes;
}

/**
 * The pending exception, cleared: its message, else its class
 * ("android.content.ActivityNotFoundException"); empty when none is pending.
 * Its causes go to the log: an ExceptionInInitializerError says nothing by
 * itself, and yt-dlp's update failed with only that (2026-11-14).
 */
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
  if (const QString causes = causesOf(env, exception); !causes.isEmpty()) {
    owl::core::applog::warning(owl::core::applog::kAndroid,
                               "Java exception {}{}", exception.toString(),
                               causes);
  }
  return message.isEmpty() ? QStringLiteral("Java exception") : message;
}

/**
 * Calls object's method: its result for an object (none for a void method).
 * If it throws, error gets takeException()'s text; else error is cleared.
 */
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

/**
 * As call(), for a method that returns an int; -1 when it throws. Its result
 * is the point of calling it: [[nodiscard]]. call() has none, since a void
 * Java method (startActivity) gives back an empty QJniObject nobody reads.
 */
template <typename... Args>
[[nodiscard]] jint callInt(const QJniObject& object, const char* name,
                           const char* signature, QString& error,
                           Args... args) {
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

}  // namespace owl::android::jni

#endif  // Q_OS_ANDROID

#endif  // JNICALL_H
