// SPDX-License-Identifier: BSD-3-Clause

/**
 * @file
 * The app's CubeView (src/presentation/demo/cubeview.h) in a page: the same
 * world and the same light, drawn by Dawn (cubepicture.h) where the phone has
 * OpenGL ES 3.2. In place of the app's cubeview.cpp. A page has one thread, so
 * the pictures are decoded on it, once they are downloaded.
 */

#include "cubeview.h"

#include <GLES3/gl3.h>
#include <emscripten/val.h>

#include <QFile>
#include <QMatrix4x4>
#include <QPointer>
#include <QQuickWindow>
#include <QRandomGenerator>
#include <QResource>
#include <QSGSimpleTextureNode>
#include <QSGTexture>
#include <QTime>
#include <algorithm>
#include <bit>
#include <cstdint>
#include <functional>
#include <utility>

#include "bytes.h"
#include "cubepicture.h"
#include "environment.h"

namespace owl::presentation::demo {

using owl::shell::CubePicture;

/** Here it is on the GPU, with all that draws it. */
struct Stone {
  std::shared_ptr<CubePicture> picture;
};

namespace {

static_assert(CubePicture::kPieces == CubeWorld::kPieces);

using Vec4 = CubePicture::World::Vec4;

Vec4 vec4(QVector3D xyz, float w) { return {xyz.x(), xyz.y(), xyz.z(), w}; }

std::array<float, 16> mat4(const QMatrix4x4& from) {
  std::array<float, 16> to{};
  std::ranges::copy_n(from.constData(), 16, to.begin());
  return to;
}

QByteArray demoFile(const char* name) {
  QFile file(QStringLiteral(":/demo/") + QLatin1StringView(name));
  return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

/** The demo's files, from the page the first time (web/ts/page.mts). */
emscripten::val fetchDemo(std::function<void(bool there)> then) {
  // Kept to the end: Qt reads them where they are.
  static QByteArray files;
  if (files.isEmpty()) {
    const emscripten::val fetched =
        co_await emscripten::val::global("owlDemo")();
    if (files.isEmpty() && !fetched.isNull()) {
      files = owl::shell::bytesOf(fetched);
      if (!QResource::registerResource(
              std::bit_cast<const uchar*>(files.constData()))) {
        files.clear();
      }
    }
  }
  then(!files.isEmpty());
  co_return emscripten::val::undefined();
}

/** The app's two places, exposed as in its cubeview.cpp. */
struct Place {
  const char* file;
  float exposed;
};
constexpr Place kDay{.file = "simons_town_rocks.hdr", .exposed = 4.4F};
constexpr Place kNight{.file = "golden_bay.hdr", .exposed = 1.6F};

std::shared_ptr<const Environment> readPlace(const Place& place) {
  const QByteArray file = demoFile(place.file);
  const auto picture = readHdr(std::as_bytes(
      std::span(file.constData(), static_cast<std::size_t>(file.size()))));
  if (!picture) return nullptr;
  auto environment = Environment::of(*picture, place.exposed);
  if (!environment) return nullptr;
  return std::make_shared<const Environment>(std::move(*environment));
}

/** world as the shaders take it, its pieces in their order. */
CubePicture::World worldOf(const CubeWorld& world,
                           const CubeWorld::Order& order,
                           const Environment& place, QSizeF size, bool glass) {
  QMatrix4x4 world_from_cube;
  world_from_cube.rotate(world.turned());
  CubePicture::World made{
      .view_from_world = mat4(world.clipFromWorld()),
      .world_from_cube = mat4(world_from_cube),
      .eye =
          vec4(world.eye(), static_cast<float>(size.width() / size.height())),
      .to_sun = vec4(place.to_sun, 0),
      .sunlight = vec4(place.sunlight, glass ? 1.0F : 0.0F)};
  std::ranges::transform(place.wall, made.wall.begin(),
                         [](QVector3D term) { return vec4(term, 0); });
  std::ranges::transform(
      order.pieces, made.pieces.begin(), [&](std::uint16_t which) {
        const CubeWorld::Piece& piece = world.pieces()[which];
        return CubePicture::World::Piece{
            .at = vec4(piece.at, piece.size * piece.shown()),
            .turn = {piece.turn.x(), piece.turn.y(), piece.turn.z(),
                     piece.turn.scalar()},
            .color = vec4(piece.color, piece.round ? 1.0F : 0.0F)};
      });
  return made;
}

/** The picture in the scene: a GL texture, which the canvas is copied to. */
class CubeNode final : public QSGSimpleTextureNode {
 public:
  CubeNode() { setOwnsTexture(true); }
  ~CubeNode() override { glDeleteTextures(1, &texture_); }
  CubeNode(const CubeNode&) = delete;
  CubeNode& operator=(const CubeNode&) = delete;

  /** What picture has just drawn, over size. */
  void show(const CubePicture& picture, QSize pixels, QSizeF size,
            QQuickWindow* window) {
    if (pixels != pixels_) {
      pixels_ = pixels;
      glDeleteTextures(1, &texture_);
      glGenTextures(1, &texture_);
      glBindTexture(GL_TEXTURE_2D, texture_);
      glTexStorage2D(GL_TEXTURE_2D, 1, GL_RGBA8, pixels.width(),
                     pixels.height());
      setTexture(QNativeInterface::QSGOpenGLTexture::fromNative(
          texture_, window, pixels));
      setFiltering(QSGTexture::Linear);
    }
    glBindTexture(GL_TEXTURE_2D, texture_);
    picture.copy();
    glBindTexture(GL_TEXTURE_2D, 0);
    setRect({QPointF(), size});
    markDirty(DirtyMaterial);
  }

 private:
  GLuint texture_ = 0;
  QSize pixels_;
};

}  // namespace

CubeView::CubeView(QQuickItem* parent)
    : QQuickItem(parent),
      world_(QRandomGenerator::global()->generate()),
      night_(darkAt(QTime::currentTime().hour())),
      // Until the browser says no.
      drawn_(true) {
  setFlag(ItemHasContents);
  const QPointer<CubeView> self(this);
  const auto failed = [self](const QString& why) {
    if (self) self->refuse(qPrintable(why));
  };
  // Its files come only once it is known that something can draw them.
  CubePicture::ask(
      [self, failed](const std::shared_ptr<CubePicture>& picture) {
        if (!self) return;
        fetchDemo([self, failed, picture](bool there) {
          if (!self) return;
          if (!there) return self->refuse("its files didn't come");
          const auto read = [](const char* name) {
            return QImage::fromData(demoFile(name));
          };
          const CubePicture::Stone stone{.color = read("rock_color.jpg"),
                                         .normal = read("rock_normal.jpg"),
                                         .arm = read("rock_arm.jpg")};
          if (stone.color.isNull() || stone.normal.isNull() ||
              stone.arm.isNull()) {
            return self->refuse("the stone can't be read");
          }
          picture->prepare(
              demoFile("cube.wgsl"), stone,
              [self, picture] {
                if (!self) return;
                self->stone_ =
                    std::make_shared<const Stone>(Stone{.picture = picture});
                self->goThere();
              },
              failed);
        });
      },
      failed);
}

void CubeView::goThere() {
  if (!stone_) return;  // It is then that it goes.
  place_ = readPlace(night_ ? kNight : kDay);
  if (!place_) return refuse("the place can't be read");
  stone_->picture->setPlace(*place_);
  update();
  emit readyChanged();
}

void CubeView::refuse(const char* why) {
  qWarning("shell: the cube isn't drawn: %s", why);
  emscripten::val::global("owlDemoShown")(false);
  refused_ = true;
  findOut();
}

void CubeView::findOut() {
  if (drawn_ == !refused_) return;
  drawn_ = !refused_;
  update();
  emit drawnChanged();
}

void CubeView::setNight(bool night) {
  if (night == night_) return;
  night_ = night;
  goThere();
  emit nightChanged();
}

void CubeView::setGlass(bool glass) {
  if (glass == glass_) return;
  glass_ = glass;
  update();
  emit glassChanged();
}

void CubeView::advance(qreal seconds) {
  world_.step(static_cast<float>(seconds));
  update();
}

void CubeView::grab() { world_.grab(); }

void CubeView::letGo() { world_.letGo(); }

void CubeView::turnBy(qreal x, qreal y) { world_.turnBy({x, y}); }

void CubeView::pinchBy(qreal scale, qreal degrees) {
  world_.pinchBy(scale, degrees);
}

void CubeView::geometryChange(const QRectF& now, const QRectF& before) {
  world_.setView(now.size());
  update();
  QQuickItem::geometryChange(now, before);
}

void CubeView::itemChange(ItemChange change, const ItemChangeData& value) {
  QQuickItem::itemChange(change, value);
}

QSGNode* CubeView::updatePaintNode(QSGNode* old, UpdatePaintNodeData*) {
  const QSize pixels =
      (size() * window()->effectiveDevicePixelRatio()).toSize();
  if (!drawn_ || !ready() || pixels.isEmpty()) {
    delete old;
    return nullptr;
  }
  auto* node = static_cast<CubeNode*>(old);
  if (node == nullptr) {
    node = new CubeNode;
    emscripten::val::global("owlDemoShown")(true);
  }
  // advance() asks again the next frame.
  if (stone_->picture->busy()) return node;
  const CubeWorld::Order order = world_.order();
  // Drawn and copied in one go: the canvas is empty once the browser gets
  // its turn back.
  stone_->picture->draw(worldOf(world_, order, *place_, size(), glass_),
                        static_cast<std::uint32_t>(order.behind), pixels);
  node->show(*stone_->picture, pixels, size(), window());
  return node;
}

}  // namespace owl::presentation::demo

#include "moc_cubeview.cpp"  // IWYU pragma: keep
