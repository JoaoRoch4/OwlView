// SPDX-License-Identifier: BSD-3-Clause

#include "profiler.h"

#include <owl/async/registry.h>
#include <owl/external/qt/async/async.h>

#include <QByteArray>
#include <QDateTime>
#include <QDir>
#include <QLocale>
#include <QSaveFile>
#include <QString>
#include <QStringList>
#include <algorithm>
#include <expected>
#include <utility>

#include "applogcalls.h"
#include "categories.h"
#include "filebrowser.h"
#include "pathaddresses.h"
#include "profiler_build.h"
#include "sampler.h"
#include "stacktext.h"
#include "symbols.h"

namespace owl::core::profiler {

namespace {

/** Each running thread, this many times a second of its own time. */
constexpr int kRate = 250;
/** The functions the log gets of a recording. */
constexpr int kLogged = 12;
/** How often a recording looks for new threads, and for its end. */
constexpr std::chrono::milliseconds kStep{50};

Profiler* live = nullptr;

/** Writes text to a new file of the Download folder: its path, or why not. */
std::expected<QString, QString> writeOut(const QByteArray& text) {
  const QString folder = QDir(owl::storage::FileBrowser::storagePath())
                             .filePath(QStringLiteral(OWL_DOWNLOAD_FOLDER));
  const QString path =
      QDir(folder).filePath(QStringLiteral("OwlView-profile-%1.txt")
                                .arg(QDateTime::currentDateTime().toString(
                                    QStringLiteral("yyyyMMdd-HHmmss"))));
  if (!QDir().mkpath(folder)) return std::unexpected(folder);
  QSaveFile file(path);
  if (!file.open(QIODevice::WriteOnly) || file.write(text) != text.size() ||
      !file.commit()) {
    return std::unexpected(file.errorString());
  }
  return path;
}

}  // namespace

Profiler::Profiler(QObject* parent) : QObject(parent) {
  if (live == nullptr) live = this;
  constexpr int kLook = 200;
  clock_.setInterval(kLook);
  connect(&clock_, &QTimer::timeout, this, [this] {
    constexpr qint64 kSecond = 1000;
    const qint64 rest = (seconds_ * kSecond) - since_.elapsed();
    setLeft(
        static_cast<int>(std::max<qint64>(0, (rest + kSecond - 1) / kSecond)));
  });
}

Profiler::~Profiler() {
  enough_ = true;
  worker_.close();
  if (live == this) live = nullptr;
}

Profiler* Profiler::instance() { return live; }

bool Profiler::available() { return kBuiltIn; }

bool Profiler::record(int seconds) {
  if (!available() || state_ != Idle) return false;
  seconds_ = std::clamp(seconds, 1, kLongest);
  enough_ = false;
  since_.start();
  setLeft(seconds_);
  clock_.start();
  setState(Recording);
  owl::core::applog::info(owl::core::applog::kCore,
                          "profiler: recording for {} s", seconds_);
  static_cast<void>(owl::external::qt::async::run(
      worker_, this, [this, seconds = seconds_] { return make(seconds); },
      [this](const Made& made) { take(made); }));
  return true;
}

void Profiler::stop() { enough_ = true; }

/** On the worker. */
Profiler::Made Profiler::make(int seconds) {
  Made made;
  if constexpr (kBuiltIn) {
    const owl::async::Busy busy("profiling the app", owl::async::kNoLimit);
    Sampler sampler;
    sampler.start(kRate);
    const auto until =
        std::chrono::steady_clock::now() + std::chrono::seconds(seconds);
    while (!enough_ && std::chrono::steady_clock::now() < until) {
      static_cast<void>(owl::async::sleep_for(kStep));
      sampler.look();
    }
    profiler::Recording recording = sampler.stop();
    owl::external::qt::async::deliver(this, [this] { setState(Reading); });
    nameThreads(recording);
    Symbols symbols;
    made.tree = std::make_shared<const CallTree>(recording, symbols);
    made.length = recording.length;
    made.lost = recording.lost;
  }
  return made;
}

void Profiler::take(const Made& made) {
  clock_.stop();
  tree_ = made.tree;
  const double length = std::chrono::duration<double>(made.length).count();
  const double busy =
      tree_ ? static_cast<double>(tree_->samples()) / kRate : 0.0;
  const QLocale locale;
  summary_ =
      tr("%1 s of processor in %2 s")
          .arg(locale.toString(busy, 'f', 1), locale.toString(length, 'f', 1));
  focus_ = 0;
  lay();
  setState(Idle);
  setView(Graph);
  owl::core::applog::info(owl::core::applog::kCore,
                          "profiler: {}, {} samples lost; the hottest:\n{}",
                          summary_, made.lost, hottest(kLogged));
  emit recorded();
}

bool Profiler::look() {
  if (!available() || state_ != Idle) return false;
  setState(Reading);
  static_cast<void>(owl::external::qt::async::run(
      worker_, this,
      [] {
        const owl::async::Busy busy("reading the call stacks");
        return stackText();
      },
      [this](const QStringList& lines) {
        stacks_ = lines;
        setState(Idle);
        setView(Stacks);
      }));
  return true;
}

void Profiler::save() {
  if (view_ == Nothing) return;
  const QString text =
      view_ == Graph ? folded() : stacks_.join(QLatin1Char('\n'));
  static_cast<void>(owl::external::qt::async::run(
      worker_, this, [text] { return writeOut(text.toUtf8()); },
      [this](const std::expected<QString, QString>& written) {
        if (written) {
          emit saved(*written);
        } else {
          emit saveFailed(written.error());
        }
      }));
}

void Profiler::setState(State state) {
  if (state == state_) return;
  state_ = state;
  emit stateChanged();
}

void Profiler::setView(View view) {
  view_ = view;
  emit viewChanged();
}

void Profiler::setLeft(int left) {
  if (left == left_) return;
  left_ = left;
  emit leftChanged();
}

void Profiler::setLeast(qreal least) {
  if (least == least_ || least <= 0) return;
  least_ = least;
  lay();
}

void Profiler::setFocus(int node) {
  if (node == focus_ || !tree_ || node < 0 ||
      std::cmp_greater_equal(node, tree_->nodes().size())) {
    return;
  }
  focus_ = node;
  lay();
}

void Profiler::lay() {
  blocks_.clear();
  rows_ = 0;
  if (tree_) {
    for (const CallTree::Block& block : tree_->blocks(focus_, least_)) {
      const CallTree::Node& node =
          tree_->nodes()[static_cast<std::size_t>(block.node)];
      FlameBlock laid;
      laid.node = block.node;
      laid.depth = block.depth;
      laid.left = block.left;
      laid.width = block.width;
      laid.label = block.node == 0 ? tr("Whole app")
                                   : QString::fromStdString(node.label);
      laid.owner = static_cast<int>(node.owner);
      laid.above = block.above;
      rows_ = std::max(rows_, block.depth + 1);
      blocks_.append(laid);
    }
  }
  emit blocksChanged();
}

QString Profiler::focusName() const {
  if (!tree_ || tree_->nodes().empty()) return {};
  return focus_ == 0
             ? tr("Whole app")
             : QString::fromStdString(
                   tree_->nodes()[static_cast<std::size_t>(focus_)].name);
}

QString Profiler::focusFile() const {
  if (!tree_ || tree_->nodes().empty()) return {};
  return QString::fromStdString(
      tree_->nodes()[static_cast<std::size_t>(focus_)].file);
}

QString Profiler::focusTime() const {
  if (!tree_ || tree_->nodes().empty()) return {};
  const CallTree::Node& node = tree_->nodes()[static_cast<std::size_t>(focus_)];
  return node.children.empty() || node.self == 0
             ? amount(node.total)
             : tr("%1, of which %2 in itself")
                   .arg(amount(node.total), amount(node.self));
}

QString Profiler::amount(std::size_t samples) const {
  constexpr double kMs = 1000.0 / kRate;
  constexpr double kHundred = 100.0;
  const auto count = static_cast<double>(samples);
  const QLocale locale;
  return QStringLiteral("%1 ms (%2%)")
      .arg(locale.toString(count * kMs, 'f', 0),
           locale.toString(
               kHundred * count / static_cast<double>(tree_->samples()), 'f',
               1));
}

QString Profiler::hottest(int count) const {
  QStringList lines;
  if (!tree_) return {};
  for (const auto& [node, samples] :
       tree_->hottest(static_cast<std::size_t>(count))) {
    lines.append(QStringLiteral("%1  %2  %3")
                     .arg(amount(samples), QString::fromStdString(node->label),
                          QString::fromStdString(node->file)));
  }
  return lines.join(QLatin1Char('\n'));
}

QString Profiler::folded() const {
  return tree_ ? QString::fromStdString(tree_->folded()) : QString();
}

}  // namespace owl::core::profiler

#include "moc_profiler.cpp"  // IWYU pragma: keep
