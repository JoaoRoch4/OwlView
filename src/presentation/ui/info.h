// SPDX-License-Identifier: BSD-3-Clause

#ifndef INFO_H
#define INFO_H

#include <qqmlregistration.h>

#include <QList>
#include <QObject>
#include <QThreadPool>
#include <QUrl>

#include "inforows.h"

namespace owl::presentation::ui {

/**
 * Info gathered as titled sections of rows, already worded (the user's
 * request, 2026-11-25). A subclass says what (gather()) and whether it
 * reads off the GUI thread (gathersOffThread()); this runs it there and
 * publishes the answer, dropping one a newer refresh made stale. Its
 * subclasses are MediaInfo, how the player plays what is on show, which the
 * info window (InfoWindow.qml) shows last, and AppInfo, the app and the
 * phone; the file itself is InfoReader's.
 */
class Info : public QObject {
  Q_OBJECT
  QML_ELEMENT
  QML_UNCREATABLE("A subclass's: MediaInfo, AppInfo")
  Q_PROPERTY(QUrl url READ url WRITE setUrl NOTIFY urlChanged FINAL)
  Q_PROPERTY(QList<owl::presentation::ui::InfoSection> sections READ sections
                 NOTIFY sectionsChanged FINAL)
  Q_PROPERTY(bool busy READ busy NOTIFY busyChanged FINAL)

 public:
  explicit Info(QObject* parent = nullptr);
  ~Info() override;

  QUrl url() const { return url_; }
  /** A new url gathers again. */
  void setUrl(const QUrl& url);
  QList<InfoSection> sections() const { return sections_; }
  /** Gathering off the GUI thread. */
  bool busy() const { return busy_; }

  /** Gathers again. */
  Q_INVOKABLE void refresh();

 signals:
  void urlChanged();
  void sectionsChanged();
  void busyChanged();

 protected:
  /**
   * What the panel shows about url; on a worker thread when
   * gathersOffThread(), so it touches nothing of the GUI's then.
   */
  virtual QList<InfoSection> gather(const QUrl& url) = 0;
  virtual bool gathersOffThread() const { return false; }
  /**
   * A subclass that gathers off the thread waits in its destructor, before
   * its gather() can be gone.
   */
  void waitForGathering();

 private:
  void publish(int generation, const QList<InfoSection>& sections);

  QUrl url_;
  QList<InfoSection> sections_;
  bool busy_ = false;
  int generation_ = 0; /**< The latest refresh's; an older answer is stale. */
  QThreadPool pool_;
};

}  // namespace owl::presentation::ui

#endif  // INFO_H
