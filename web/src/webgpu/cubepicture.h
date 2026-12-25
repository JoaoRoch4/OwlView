// SPDX-License-Identifier: BSD-3-Clause

#ifndef CUBEPICTURE_H
#define CUBEPICTURE_H

#include <webgpu/webgpu_cpp.h>

#include <QByteArray>
#include <QImage>
#include <QSize>
#include <QString>
#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>

namespace owl::presentation::demo {
struct Environment;
}

namespace owl::shell {

/**
 * The demo's cube, drawn by Dawn (the user, 2026-12-25: "instala o google dawn
 * na demo", "o cubo na página desenhado pelo Dawn"): WebGPU through its C++
 * API, emdawnwebgpu, which in a page is the browser's own. Qt Quick has no
 * WebGPU and stays with WebGL, so the cube is drawn on a canvas nobody sees,
 * and copied from there to the GL texture an item shows (cubeview.cpp).
 *
 * What it makes on the GPU goes with it.
 */
class CubePicture : public std::enable_shared_from_this<CubePicture> {
 public:
  static constexpr std::size_t kPieces = 240;

  /** cube.wgsl's World. */
  struct World {
    using Vec4 = std::array<float, 4>;
    struct Piece {
      Vec4 at;
      Vec4 turn;
      Vec4 color;
    };
    std::array<float, 16> view_from_world{};
    std::array<float, 16> world_from_cube{};
    Vec4 eye{};
    Vec4 to_sun{};
    Vec4 sunlight{}; /**< Its last: 1 for a cube of glass. */
    std::array<Vec4, 9> wall{};
    std::array<Piece, kPieces> pieces{};
  };
  static_assert(sizeof(World) == 320 + 48 * kPieces);

  /** The stone's pictures, as cubeview.cpp of the app names them. */
  struct Stone {
    QImage color;
    QImage normal;
    QImage arm;
  };

  using Failed = std::function<void(const QString& why)>;

  /**
   * Asks the browser for its GPU: one of the two is called, once. failed may
   * be called much later too: the GPU was lost.
   */
  static void ask(std::function<void(std::shared_ptr<CubePicture>)> got,
                  const Failed& failed);

  ~CubePicture();
  CubePicture(const CubePicture&) = delete;
  CubePicture& operator=(const CubePicture&) = delete;

  /** Compiles the shaders and takes the stone; then one of the two. */
  void prepare(const QByteArray& shaders, const Stone& stone,
               const std::function<void()>& ready, const Failed& failed);
  void setPlace(const presentation::demo::Environment& place);

  /**
   * The GPU still has the last pictures to draw: another would only wait
   * behind them, and the cube would follow the finger ever later.
   */
  bool busy() const { return waiting_ >= kMostWaiting; }
  /** Draws world on the canvas; the first behind pieces go before the cube. */
  void draw(const World& world, std::uint32_t behind, QSize pixels);
  /** The canvas into the GL texture bound, which has its size. */
  void copy() const;

 private:
  CubePicture(wgpu::Instance instance, wgpu::Adapter adapter,
              wgpu::Device device);

  static constexpr int kMostWaiting = 2;

  /** The drawing's steps, by their entry points in cube.wgsl. */
  enum Step : std::uint8_t { kGround, kPiece, kStone, kGlass, kShadow, kSteps };

  void makeLayouts();
  void bindPictures();
  void resize(QSize pixels);
  wgpu::TextureView pyramidOf(QImage picture) const;

  wgpu::Instance instance_;
  wgpu::Adapter adapter_;
  wgpu::Device device_;
  /** Where Emscripten finds the canvas. */
  std::string name_;
  wgpu::Surface canvas_;
  wgpu::TextureFormat format_ = wgpu::TextureFormat::Undefined;

  wgpu::BindGroupLayout world_layout_;
  wgpu::BindGroupLayout pictures_layout_;
  wgpu::Buffer world_;
  wgpu::Sampler sampler_;
  wgpu::BindGroup world_bound_;
  wgpu::BindGroup pictures_bound_;
  std::array<wgpu::RenderPipeline, kSteps> steps_;
  std::size_t missing_ = kSteps;

  wgpu::TextureView color_;
  wgpu::TextureView normal_;
  wgpu::TextureView arm_;
  wgpu::TextureView place_;
  /** The confetti behind the cube, for the glass to bend. */
  wgpu::TextureView behind_;
  QSize pixels_;
  /** Pictures sent and not finished yet. */
  int waiting_ = 0;
};

}  // namespace owl::shell

#endif  // CUBEPICTURE_H
