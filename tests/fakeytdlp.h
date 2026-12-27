// SPDX-License-Identifier: BSD-3-Clause

#ifndef FAKEYTDLP_H
#define FAKEYTDLP_H

#include <QByteArray>
#include <QDir>
#include <QFile>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>
#include <QtGlobal>

// A yt-dlp for the tests, first on PATH while it lives (off Android,
// ytdlp::run() looks one up there each run): it logs where it was told to
// write, keeps running while its hold file exists, then saves a small file
// where yt-dlp would and tells its path as --print-to-file asks. The cloud
// has no yt-dlp, and a real one would need the network.
class FakeYtDlp {
 public:
  FakeYtDlp() : old_path_(qgetenv("PATH")) {
    // The script, line by line: no raw string literals in the tests (the
    // Termux moc found no Q_OBJECT class past one).
    static const char* const kScript[] = {
        "#!/bin/sh",
        "home=; temp=; print=",
        "while [ $# -gt 0 ]; do",
        "  case \"$1\" in",
        "    -P) case \"$2\" in home:*) home=${2#home:} ;;"
        " temp:*) temp=${2#temp:} ;; esac; shift ;;",
        "    --print-to-file) print=$3; shift 2 ;;",
        // Only a list's pages, as setList() has them.
        "    --flat-playlist) echo list >> \"$FAKE_YTDLP_LOG\";"
        " cat \"$FAKE_YTDLP_LIST\"; exit 0 ;;",
        "  esac",
        "  shift",
        "done",
        // A site's refusal, once (refuseOnce()).
        "if rm \"$FAKE_YTDLP_REFUSE\" 2>/dev/null; then",
        "  echo 'ERROR: [generic] Unable to download webpage: HTTP Error 429:"
        " Too Many Requests' >&2",
        "  exit 1",
        "fi",
        "mkdir -p \"$temp\"",
        // Another run of the same download still alive: two writers.
        "if [ -f \"$temp/.pid\" ] && kill -0 \"$(cat \"$temp/.pid\")\""
        " 2>/dev/null; then",
        "  echo overlap >> \"$FAKE_YTDLP_LOG\"",
        "fi",
        "echo $$ > \"$temp/.pid\"",
        "echo \"start $$ $temp $home\" >> \"$FAKE_YTDLP_LOG\"",
        // Its nice, the 19th field of its stat (its name has no space).
        "echo \"nice $(cut -d' ' -f19 /proc/$$/stat)\" >> \"$FAKE_YTDLP_LOG\"",
        "echo \"[download] Destination: $temp/fake.mp4\"",
        "while [ -e \"$FAKE_YTDLP_HOLD\" ]; do",
        "  echo \"[download]  50.0% of 1.00MiB at 1.00MiB/s ETA 00:01\"",
        "  sleep 0.1",
        "done",
        "mkdir -p \"$home\"",
        "echo data > \"$home/fake-$$.mp4\"",
        "echo \"$home/fake-$$.mp4\" > \"$print\"",
    };
    QByteArray script;
    for (const char* line : kScript) script.append(line).append('\n');
    QFile program(dir_.filePath(QStringLiteral("yt-dlp")));
    if (program.open(QIODevice::WriteOnly)) program.write(script);
    program.close();
    program.setPermissions(QFile::ReadOwner | QFile::WriteOwner |
                           QFile::ExeOwner | QFile::ReadGroup |
                           QFile::ExeGroup | QFile::ReadOther |
                           QFile::ExeOther);
    QFile hold(holdPath());
    if (hold.open(QIODevice::WriteOnly)) hold.close();
    qputenv("FAKE_YTDLP_LOG", QFile::encodeName(logPath()));
    qputenv("FAKE_YTDLP_HOLD", QFile::encodeName(holdPath()));
    qputenv("FAKE_YTDLP_LIST", QFile::encodeName(listPath()));
    qputenv("FAKE_YTDLP_REFUSE", QFile::encodeName(refusePath()));
    qputenv("PATH", QFile::encodeName(dir_.path()) + ':' + old_path_);
  }

  ~FakeYtDlp() {
    release();
    qputenv("PATH", old_path_);
    qunsetenv("FAKE_YTDLP_LOG");
    qunsetenv("FAKE_YTDLP_HOLD");
    qunsetenv("FAKE_YTDLP_LIST");
    qunsetenv("FAKE_YTDLP_REFUSE");
  }

  FakeYtDlp(const FakeYtDlp&) = delete;
  FakeYtDlp& operator=(const FakeYtDlp&) = delete;

  // The runs held so far, and those to come, finish.
  void release() { QFile::remove(holdPath()); }

  // The next run fails as a site refusing too many requests does (HTTP 429).
  void refuseOnce() const {
    QFile refuse(refusePath());
    if (refuse.open(QIODevice::WriteOnly)) refuse.close();
  }
  // The nice each run had, in order.
  QStringList nices() const {
    QStringList values;
    for (const QString& line : lines()) {
      if (line.startsWith(QLatin1String("nice "))) values.append(line.mid(5));
    }
    return values;
  }
  // What a list's page answers, a line a video.
  void setList(const QByteArray& lines) const {
    QFile file(listPath());
    if (file.open(QIODevice::WriteOnly)) file.write(lines);
  }

  // One per run so far: "<pid> <temp> <home>".
  QStringList starts() const {
    QStringList runs;
    for (const QString& line : lines()) {
      if (line.startsWith(QLatin1String("start "))) runs.append(line.mid(6));
    }
    return runs;
  }

  // Whether a run started while another of the same download still ran.
  bool overlapped() const {
    return lines().contains(QStringLiteral("overlap"));
  }

  QString log() const {
    QFile file(logPath());
    return file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.readAll())
                                          : QString();
  }

 private:
  QString logPath() const { return dir_.filePath(QStringLiteral("log")); }
  QString holdPath() const { return dir_.filePath(QStringLiteral("hold")); }
  QString listPath() const { return dir_.filePath(QStringLiteral("list")); }
  QString refusePath() const { return dir_.filePath(QStringLiteral("refuse")); }
  QStringList lines() const { return log().split(u'\n', Qt::SkipEmptyParts); }

  QTemporaryDir dir_;
  QByteArray old_path_;
};

#endif  // FAKEYTDLP_H
