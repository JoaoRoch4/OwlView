// SPDX-License-Identifier: BSD-3-Clause

#include "appcommands.h"

#include <QJsonDocument>
#include <QMetaProperty>
#include <QQuickItem>
#include <QUrl>
#include <algorithm>
#include <array>

#include "appexit.h"
#include "applog.h"
#include "applogcalls.h"
#include "deviceinfo.h"
#include "preferences.h"
#include "profiler.h"
#include "stacktext.h"
#include "threadwatch.h"
#include "thumbservice.h"

namespace owl::core::commands {

namespace {

using Reply = AppCommands::Reply;

/** A word of a typed line, and where its first unquoted `=` is. */
struct Word {
  QString text;
  qsizetype equals = -1;
};

Reply failed(const QString& why) { return {.ok = false, .text = why}; }

/** What a command gets: the commands object and its arguments. */
struct Call {
  AppCommands& self;
  const QJsonObject& given;

  /** An argument; a command's own key falls back to the plain words. */
  QString string(const char* key) const {
    const QJsonValue value = given.value(QLatin1String(key));
    if (!value.isUndefined()) {
      return value.isString() ? value.toString() : value.toVariant().toString();
    }
    return given.value(QStringLiteral("value")).toString();
  }
};

/** The first item named name under item, itself included. */
QQuickItem* findNamed(QQuickItem* item, const QString& name) {
  if (!item) return nullptr;
  if (item->objectName() == name) return item;
  for (QQuickItem* child : item->childItems()) {
    if (QQuickItem* found = findNamed(child, name)) return found;
  }
  return nullptr;
}

/** A command: its name, what it does for help, and the function. */
struct Command {
  QLatin1StringView name;
  QUtf8StringView help; /**< UTF-8: a description may hold an "…". */
  Reply (*run)(const Call& call);
};

Reply helpReply(const Call& call);
Reply profileReply(const Call& call);

constexpr QLatin1StringView kNoProfiler(
    "only the debug apps can profile themselves");

// The table, not a ladder of ifs (the user, 2026-12-07: "procure por pilhas
// de if e substitua por variant com ponteiro de função ou lambda e array
// constexpr. nao por std function que ocupa heap"): the lambdas capture
// nothing, so each is a plain function pointer.
constexpr auto kCommands = std::to_array<Command>({
    {QLatin1StringView("home"), QUtf8StringView("the home screen [tab=…]"),
     [](const Call& c) {
       emit c.self.homeRequested(c.string("tab"));
       return Reply{};
     }},
    {QLatin1StringView("drawer"),
     QUtf8StringView("a drawer: which=playlist|browser|settings, or none "
                     "to close them"),
     [](const Call& c) {
       emit c.self.drawerRequested(c.string("which"));
       return Reply{};
     }},
    {QLatin1StringView("thumbCache"),
     QUtf8StringView("makes every thumbnail the gallery lacks, on every "
                     "core; stop=1 ends it"),
     [](const Call& c) {
       emit c.self.thumbCacheRequested(!c.string("stop").isEmpty());
       return Reply{};
     }},
    {QLatin1StringView("showTab"),
     QUtf8StringView("the drawer's tab: tab=playlists|history|…"),
     [](const Call& c) {
       QObject* lists = c.self.mediaLists();
       if (!lists || !QMetaObject::invokeMethod(
                         lists, "showTab", Q_ARG(QString, c.string("tab")))) {
         return failed(QStringLiteral("no lists to show a tab of"));
       }
       return Reply{};
     }},
    {QLatin1StringView("scrollTo"),
     QUtf8StringView("a list to a row: objectName=… index=…"),
     [](const Call& c) {
       QQuickWindow* window = c.self.window();
       if (!window || !window->isExposed() || !window->contentItem()) {
         return failed(QStringLiteral("the window isn't on screen"));
       }
       const QString name = c.string("objectName");
       QQuickItem* list = findNamed(window->contentItem(), name);
       if (!list) return failed(QStringLiteral("no list named ") + name);
       // ListView.Contain (4): the item comes fully into view.
       constexpr int kContain = 4;
       if (!QMetaObject::invokeMethod(list, "positionViewAtIndex",
                                      Q_ARG(int, c.string("index").toInt()),
                                      Q_ARG(int, kContain))) {
         return failed(name + QStringLiteral(" is no list"));
       }
       return Reply{};
     }},
    {QLatin1StringView("play"), QUtf8StringView("plays a file or link: url=…"),
     [](const Call& c) {
       const QUrl url(c.string("url"));
       if (!url.isValid() || url.isEmpty()) {
         return failed(QStringLiteral("no url"));
       }
       QObject* session = c.self.playerSession();
       if (!session ||
           !QMetaObject::invokeMethod(session, "playOutside", Q_ARG(QUrl, url),
                                      Q_ARG(QString, QString()))) {
         return failed(QStringLiteral("no session to play in"));
       }
       return Reply{};
     }},
    {QLatin1StringView("redoThumbs"),
     QUtf8StringView("makes every thumbnail again"),
     [](const Call&) {
       owl::media::thumbs::ThumbService* thumbs =
           owl::media::thumbs::ThumbService::instance();
       if (!thumbs) return failed(QStringLiteral("no thumbnail service"));
       thumbs->redoAll();
       return Reply{};
     }},
    {QLatin1StringView("blur"),
     QUtf8StringView("blurs the thumbnails and the player, and shows the "
                     "file names as emoji: on|off; none says which"),
     [](const Call& c) {
       owl::core::Preferences* prefs = owl::core::Preferences::instance();
       if (!prefs) return failed(QStringLiteral("no preferences"));
       const QString state = c.string("state");
       const bool on = state == QStringLiteral("on");
       if (!on && !state.isEmpty() && state != QStringLiteral("off")) {
         return failed(QStringLiteral("blur on or blur off"));
       }
       if (!state.isEmpty()) prefs->setBlurThumbs(on);
       if (!on && !state.isEmpty() && prefs->blurThumbs()) {
         return Reply{.text = QStringLiteral("blur on until the phone's lock "
                                             "opens: it is asking")};
       }
       return Reply{.text = prefs->blurThumbs() ? QStringLiteral("blur on")
                                                : QStringLiteral("blur off")};
     }},
    {QLatin1StringView("setPreference"),
     QUtf8StringView("a setting: name=… value=…"),
     [](const Call& c) {
       owl::core::Preferences* prefs = owl::core::Preferences::instance();
       if (!prefs) return failed(QStringLiteral("no preferences"));
       const QString property =
           c.given.value(QStringLiteral("name")).toString();
       const int index = prefs->metaObject()->indexOfProperty(
           property.toLatin1().constData());
       if (index < 0)
         return failed(QStringLiteral("no preference ") + property);
       const QMetaProperty meta = prefs->metaObject()->property(index);
       QVariant value = c.given.value(QStringLiteral("value")).toVariant();
       if (!meta.isWritable() || !value.convert(meta.metaType()) ||
           !meta.write(prefs, value)) {
         return failed(QStringLiteral("can't set ") + property);
       }
       return Reply{};
     }},
    {QLatin1StringView("help"), QUtf8StringView("these lines"), helpReply},
    {QLatin1StringView("clear"), QUtf8StringView("empties the log window"),
     [](const Call& c) {
       emit c.self.clearRequested();
       return Reply{};
     }},
    {QLatin1StringView("level"),
     QUtf8StringView("the log's level: debug|info|warning|error; none says "
                     "which"),
     [](const Call& c) {
       owl::core::applog::AppLog& log = owl::core::applog::AppLog::instance();
       QString name = c.string("level");
       if (name.isEmpty()) return Reply{.text = log.levelName()};
       if (owl::core::Preferences* prefs = owl::core::Preferences::instance()) {
         prefs->setLogLevel(name);
         if (prefs->logLevel() != name) name.clear();
       }
       if (!log.setLevelName(name)) {
         return failed(QStringLiteral("no level %1 (debug, info, warning, "
                                      "error)")
                           .arg(c.string("level")));
       }
       return Reply{.text = QStringLiteral("level ") + name};
     }},
    {QLatin1StringView("log"), QUtf8StringView("switches the log: on|off"),
     [](const Call& c) {
       const QString state = c.string("state");
       if (state != QStringLiteral("on") && state != QStringLiteral("off")) {
         return failed(QStringLiteral("log on or log off"));
       }
       // Off, the log's own thread ends too (AppLog::setEnabled).
       owl::core::applog::AppLog::instance().setEnabled(state ==
                                                        QStringLiteral("on"));
       return Reply{.text = QStringLiteral("log ") + state};
     }},
    {QLatin1StringView("threads"),
     QUtf8StringView("the app's threads: what each is at, since when"),
     [](const Call&) { return Reply{.text = owl::core::ThreadWatch::list()}; }},
    {QLatin1StringView("stacks"),
     QUtf8StringView("every thread's call stack, now (the debug apps)"),
     [](const Call&) {
       const QStringList lines = owl::core::profiler::stackText();
       return lines.isEmpty() ? failed(kNoProfiler)
                              : Reply{.text = lines.join(QLatin1Char('\n'))};
     }},
    {QLatin1StringView("profile"),
     QUtf8StringView("where the processor goes (the debug apps): seconds=… "
                     "records; none tells what the last one found, folded=1 "
                     "every stack of it"),
     profileReply},
    {QLatin1StringView("info"),
     QUtf8StringView("the phone's hardware and its APIs, as the log starts"),
     [](const Call&) {
       return Reply{.text =
                        owl::core::deviceinfo::lines().join(QLatin1Char('\n'))};
     }},
    {QLatin1StringView("quit"),
     QUtf8StringView("ends the app: the lists saved, the server closed"),
     [](const Call&) {
       owl::android::app::closeApp();
       return Reply{};
     }},
    {QLatin1StringView("filter"),
     QUtf8StringView("shows only the lines with the text; none shows all"),
     [](const Call& c) {
       emit c.self.filterRequested(c.string("text"));
       return Reply{};
     }},
});

Reply profileReply(const Call& call) {
  using owl::core::profiler::Profiler;
  Profiler* profiler = Profiler::instance();
  if (!profiler || !Profiler::available()) return failed(kNoProfiler);
  if (profiler->state() != Profiler::Idle) {
    return failed(
        QStringLiteral("at it already, %1 s left").arg(profiler->left()));
  }
  if (call.given.contains(QLatin1StringView("folded"))) {
    return Reply{.text = profiler->folded()};
  }
  const QString asked = call.string("seconds");
  if (!asked.isEmpty()) {
    bool number = false;
    const int seconds = asked.toInt(&number);
    if (!number || seconds < 1 || seconds > Profiler::kLongest) {
      return failed(
          QStringLiteral("seconds is 1 to %1").arg(Profiler::kLongest));
    }
    profiler->record(seconds);
    return Reply{.text = QStringLiteral("recording for %1 s; `profile` then "
                                        "tells what it found")
                             .arg(seconds)};
  }
  constexpr int kLines = 40;
  const QString found = profiler->hottest(kLines);
  return found.isEmpty()
             ? failed(
                   QStringLiteral("nothing recorded yet: profile seconds=10"))
             : Reply{.text = profiler->summary() + QLatin1Char('\n') + found};
}

Reply helpReply(const Call& /*call*/) {
  QStringList lines;
  for (const Command& command : kCommands) {
    lines.append(command.name + QStringLiteral(" — ") +
                 command.help.toString());
  }
  return Reply{.text = lines.join(QLatin1Char('\n'))};
}

/** The names that look like a mistyped one: same start, or one in the other. */
QStringList likeNames(const QString& given) {
  QStringList like;
  for (const Command& command : kCommands) {
    const QString name = command.name;
    if (name.left(2).compare(given.left(2), Qt::CaseInsensitive) == 0 ||
        name.contains(given, Qt::CaseInsensitive) ||
        given.contains(name, Qt::CaseInsensitive)) {
      like.append(name);
    }
  }
  return like;
}

QString jsonText(const QJsonObject& object) {
  return QString::fromUtf8(
      QJsonDocument(object).toJson(QJsonDocument::Compact));
}

}  // namespace

std::optional<Parsed> parseLine(const QString& line) {
  QList<Word> words;
  Word word;
  bool quoted = false;
  bool inWord = false;
  for (const QChar ch : line) {
    if (ch == QLatin1Char('"')) {
      quoted = !quoted;
      inWord = true;
      continue;
    }
    if (!quoted && ch.isSpace()) {
      if (inWord) words.append(std::exchange(word, Word{}));
      inWord = false;
      continue;
    }
    if (!quoted && ch == QLatin1Char('=') && word.equals < 0) {
      word.equals = word.text.size();
    }
    word.text.append(ch);
    inWord = true;
  }
  if (quoted) return std::nullopt;
  if (inWord) words.append(word);
  if (words.isEmpty()) return std::nullopt;

  Parsed parsed{.name = words.first().text, .args = {}};
  QStringList plain;
  for (qsizetype i = 1; i < words.size(); ++i) {
    const Word& w = words.at(i);
    if (w.equals > 0) {
      parsed.args.insert(w.text.left(w.equals), w.text.mid(w.equals + 1));
    } else {
      plain.append(w.text);
    }
  }
  if (!plain.isEmpty()) {
    parsed.args.insert(QStringLiteral("value"), plain.join(QLatin1Char(' ')));
  }
  return parsed;
}

AppCommands::AppCommands(QObject* parent) : QObject(parent) {}

void AppCommands::setWindow(QQuickWindow* window) {
  if (window_ == window) return;
  window_ = window;
  emit windowChanged();
}

void AppCommands::setPlayerSession(QObject* session) {
  if (session_ == session) return;
  session_ = session;
  emit playerSessionChanged();
}

void AppCommands::setMediaLists(QObject* lists) {
  if (lists_ == lists) return;
  lists_ = lists;
  emit mediaListsChanged();
}

AppCommands::Reply AppCommands::call(const QString& name,
                                     const QJsonObject& args) {
  const auto* found = std::ranges::find_if(
      kCommands,
      [&name](const Command& command) { return name == command.name; });
  if (found == kCommands.end()) {
    const QStringList like = likeNames(name);
    return failed(QStringLiteral("unknown command ") + name +
                  (like.isEmpty() ? QStringLiteral("; help lists them")
                                  : QStringLiteral("; did you mean ") +
                                        like.join(QStringLiteral(", ")) +
                                        QLatin1Char('?')));
  }
  const Reply reply = found->run(Call{.self = *this, .given = args});
  if (reply.ok) {
    owl::core::applog::info(
        owl::core::applog::kCommand, "{}",
        reply.text.isEmpty() ? QStringLiteral("done") : reply.text);
  } else {
    owl::core::applog::warning(owl::core::applog::kCommand, "error: {}",
                               reply.text);
  }
  return reply;
}

QString AppCommands::run(const QString& line) {
  if (line.trimmed().isEmpty()) return {};
  owl::core::applog::info(owl::core::applog::kCommand, "> {}", line.trimmed());
  const std::optional<Parsed> parsed = parseLine(line);
  if (!parsed) {
    owl::core::applog::warning(owl::core::applog::kCommand,
                               "error: an unclosed quote");
    return QStringLiteral("error: an unclosed quote");
  }
  const Reply reply = call(parsed->name, parsed->args);
  if (!reply.ok) return QStringLiteral("error: ") + reply.text;
  return reply.text.isEmpty() ? QStringLiteral("done") : reply.text;
}

QString AppCommands::run(const QString& name, const QJsonObject& args) {
  owl::core::applog::info(owl::core::applog::kCommand, "> {} {}", name,
                          jsonText(args));
  const Reply reply = call(name, args);
  if (!reply.ok) return jsonText({{QStringLiteral("error"), reply.text}});
  QJsonObject done{{QStringLiteral("done"), true}};
  if (!reply.text.isEmpty()) done.insert(QStringLiteral("text"), reply.text);
  return jsonText(done);
}

QStringList AppCommands::names() const {
  QStringList names;
  for (const Command& command : kCommands) names.append(command.name);
  return names;
}

QStringList AppCommands::complete(const QString& prefix) const {
  QStringList found;
  for (const Command& command : kCommands) {
    const QString name = command.name;
    if (name.startsWith(prefix, Qt::CaseInsensitive)) found.append(name);
  }
  return found;
}

}  // namespace owl::core::commands

#include "moc_appcommands.cpp"  // IWYU pragma: keep
