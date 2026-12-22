// SPDX-License-Identifier: BSD-3-Clause
#include "gpuastc.h"

#include <owl/async/future.h>
#include <owl/glesk/glesk.h>

#include <QFile>
#include <QImage>
#include <QString>
#include <bit>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <optional>
#include <string>
#include <thread>
#include <utility>

#include "applogcalls.h"

namespace owl::media::thumbs {

namespace {

/** The shader, from the resources (CMakeLists.txt, "shaders"). */
constexpr auto kShader = ":/shaders/astc4x4.comp.gles";
/** Its workgroup: 8 x 8 blocks (the shader's local_size). */
constexpr std::uint32_t kGroup = 8;
/**
 * On the GPU for longer than this is a hang: logged, and no encoder until it
 * comes back. The slowest page seen on the Adreno 610 took 1.2 s
 * (2048x1152, 2026-12-22).
 */
constexpr std::chrono::milliseconds kHung{5000};
/** What a caller waits for its blocks, the ones queued before it included. */
constexpr std::chrono::seconds kPatience{15};

/** The shader's push constants: the picture and its blocks. */
struct Push {
  std::uint32_t width;
  std::uint32_t height;
  std::uint32_t columns;
  std::uint32_t rows;
};
static_assert(sizeof(Push) == 16);

using Pipeline = owl::gl::pipeline<owl::gl::kind::compute>;

/** What the encoder's first job finds out about its GPU. */
struct Made {
  Pipeline* pipeline;  /**< Held by the worker until its thread stops. */
  std::size_t largest; /**< GL_MAX_SHADER_STORAGE_BLOCK_SIZE; 0: unknown. */
  std::string renderer;
  std::string version;
};

/** The driver's words and the GPU thread's own (a hang, a reset). */
void toLog(const owl::glesk::Message& message) {
  if (message.severity == owl::glesk::Severity::High) {
    owl::core::applog::warning(owl::core::applog::kMedia, "gpu astc: {}: {}",
                               message.type, message.text);
  } else {
    owl::core::applog::debug(owl::core::applog::kMedia, "gpu astc: {}: {}",
                             message.type, message.text);
  }
}

/** The shader linked, and what the GPU says it is. On the GPU's thread. */
owl::gl::Result<Made> prepare(owl::glesk::Worker& worker, std::string source) {
  auto shader = owl::gl::shader<owl::gl::Stage::compute>::from_text(
      std::move(source), "astc4x4.comp.gles");
  if (!shader) return std::unexpected(shader.error());
  auto pipeline = Pipeline::create({.shader = *shader, .name = "astc4x4"});
  if (!pipeline) return std::unexpected(pipeline.error());
  GLint largest = 0;
  glGetIntegerv(GL_MAX_SHADER_STORAGE_BLOCK_SIZE, &largest);
  const auto text = [](GLenum name) {
    const GLubyte* value = glGetString(name);
    // glGetString's bytes are chars
    return value != nullptr ? std::string(std::bit_cast<const char*>(value))
                            : std::string("?");
  };
  return Made{.pipeline = &worker.hold(std::move(*pipeline)),
              .largest = largest > 0 ? static_cast<std::size_t>(largest) : 0,
              .renderer = text(GL_RENDERER),
              .version = text(GL_VERSION)};
}

/**
 * Runs work on the GPU's thread and, once the GPU is done with it, take on
 * its value there; waits for what take returns, never forever. After a
 * timeout the job may still run: work owns what it reads.
 */
template <typename Value, typename Work, typename Take>
std::expected<Value, QString> ask(owl::glesk::GpuThread& gpu, Work work,
                                  Take take) {
  using Answer = std::expected<Value, QString>;
  owl::async::promise<std::jthread, Answer> promise;
  auto answer = promise.get_future();
  const auto sent = gpu.submit(
      std::move(work), [promise = std::move(promise),
                        take = std::move(take)](auto result) mutable {
        promise.set_value(
            result ? Answer(take(std::move(*result)))
                   : Answer(std::unexpect,
                            QString::fromStdString(result.error().report())));
      });
  if (!sent) {
    return std::unexpected(QString::fromStdString(sent.error().report()));
  }
  if (const auto done = gpu.wait(*sent, kPatience); !done) {
    return std::unexpected(QString::fromStdString(done.error().report()));
  }
  return answer.get().value_or(
      Answer(std::unexpect, QStringLiteral("the encoder gave no answer")));
}

}  // namespace

/**
 * The GPU's thread and what its first job made. Written once, by gl(): read
 * without the lock after that.
 */
struct GpuAstc::Gl {
  std::unique_ptr<owl::glesk::GpuThread> thread;
  Pipeline* pipeline = nullptr; /**< For the thread's jobs only. */
  std::size_t largest = 0;
};

/**
 * Never destroyed, on purpose: at exit EGL may already be torn down (Mesa
 * finishes its displays in an atexit handler registered after this one),
 * and the process takes the thread and its context with it anyway.
 */
GpuAstc& GpuAstc::shared() {
  static GpuAstc* const encoder = std::make_unique<GpuAstc>().release();
  return *encoder;
}

GpuAstc::~GpuAstc() = default;

bool GpuAstc::ready() {
  const Gl* made = gl();
  if (made == nullptr) return false;
  const auto state = made->thread->info().state;
  return state != owl::glesk::ThreadState::Lost &&
         state != owl::glesk::ThreadState::Hung;
}

/**
 * The thread on the first call, with its context, then the shader in it.
 * Whatever fails says why, once.
 */
GpuAstc::Gl* GpuAstc::gl() {
  const owl::core::MutexLocker lock(&mutex_);
  if (tried_) return gl_.get();
  tried_ = true;
  const auto fail = [](const QString& why) {
    owl::core::applog::warning(owl::core::applog::kMedia,
                               "gpu astc: no encoder: {}", why);
    return nullptr;
  };
  QFile file(QString::fromLatin1(kShader));
  if (!file.open(QIODevice::ReadOnly)) {
    return fail(QStringLiteral("no shader in the resources"));
  }
  auto thread =
      owl::glesk::GpuThread::create({.name = "astc",
                                     .gpu_timeout = kHung,
                                     .context = {.on_message = &toLog}});
  if (!thread) return fail(QString::fromStdString(thread.error().report()));
  auto made = ask<Made>(
      **thread,
      [source = file.readAll().toStdString()](owl::glesk::Worker& worker) {
        return prepare(worker, source);
      },
      [](Made found) { return found; });
  if (!made) return fail(made.error());
  owl::core::applog::info(owl::core::applog::kMedia,
                          "gpu astc: encoder on {} ({}), buffers up to {} MB",
                          made->renderer, made->version, made->largest >> 20);
  gl_ = std::make_unique<Gl>(Gl{.thread = std::move(*thread),
                                .pipeline = made->pipeline,
                                .largest = made->largest});
  return gl_.get();
}

std::expected<std::vector<std::byte>, QString> GpuAstc::encode(
    std::span<const std::byte> pixels, int width, int height) {
  auto kept = std::make_shared<const std::vector<std::byte>>(pixels.begin(),
                                                             pixels.end());
  auto blocks =
      run({{.pixels = *kept, .width = width, .height = height}}, kept);
  if (!blocks) return std::unexpected(blocks.error());
  return std::move(blocks->front());
}

/**
 * One dispatch per picture: its pixels in a storage buffer, a block per
 * invocation into another. The blocks are read back once the GPU is past
 * the last dispatch, so there is one wait and not one for every level of a
 * pyramid (nine at 256x192).
 */
std::expected<std::vector<std::vector<std::byte>>, QString> GpuAstc::run(
    std::vector<Picture> pictures, std::shared_ptr<const void> owner) {
  Gl* const encoder = gl();
  if (encoder == nullptr) return std::unexpected(QStringLiteral("no encoder"));
  for (const Picture& picture : pictures) {
    if (picture.width <= 0 || picture.height <= 0) {
      return std::unexpected(QStringLiteral("no pixels"));
    }
    if (picture.pixels.size() != static_cast<std::size_t>(picture.width) *
                                     static_cast<std::size_t>(picture.height) *
                                     4) {
      return std::unexpected(QStringLiteral("%1 bytes for %2x%3 pixels")
                                 .arg(picture.pixels.size())
                                 .arg(picture.width)
                                 .arg(picture.height));
    }
    if (encoder->largest > 0 && picture.pixels.size() > encoder->largest) {
      return std::unexpected(QStringLiteral("%1x%2 is past the GPU's buffers")
                                 .arg(picture.width)
                                 .arg(picture.height));
    }
  }
  using Buffers = std::vector<owl::gl::Buffer>;
  auto dispatch = [pictures = std::move(pictures), owner = std::move(owner),
                   pipeline = encoder->pipeline]() -> owl::gl::Result<Buffers> {
    Buffers made;
    made.reserve(pictures.size());
    for (const Picture& picture : pictures) {
      const auto w = static_cast<std::uint32_t>(picture.width);
      const auto h = static_cast<std::uint32_t>(picture.height);
      const Push push{
          .width = w, .height = h, .columns = (w + 3) / 4, .rows = (h + 3) / 4};
      // Deleted at the end of the turn: GL keeps it until its dispatch ran.
      auto input = owl::gl::Buffer::create({.size = picture.pixels.size(),
                                            .usage = owl::gl::Usage::storage,
                                            .data = picture.pixels});
      if (!input) return std::unexpected(input.error());
      auto blocks = owl::gl::Buffer::create(
          {.size = std::size_t{push.columns} * push.rows * 16,
           .usage = owl::gl::Usage::readback});
      if (!blocks) return std::unexpected(blocks.error());
      const auto ran = owl::gl::use(*pipeline)
                           .bind("pixels", *input)
                           .bind("blocks", *blocks)
                           .push(push)
                           .dispatch((push.columns + kGroup - 1) / kGroup,
                                     (push.rows + kGroup - 1) / kGroup);
      if (!ran) return std::unexpected(ran.error());
      made.push_back(std::move(*blocks));
    }
    return made;
  };
  using Blocks = std::vector<std::vector<std::byte>>;
  return ask<Blocks>(*encoder->thread, std::move(dispatch),
                     [](const Buffers& made) {
                       Blocks out;
                       out.reserve(made.size());
                       for (const owl::gl::Buffer& blocks : made)
                         out.push_back(blocks.read());
                       return out;
                     });
}

std::expected<owl::texture::KtxTex, QString> GpuAstc::encode(
    const QImage& image) {
  if (image.isNull()) return std::unexpected(QStringLiteral("no picture"));
  const QImage rgba =
      image.convertToFormat(QImage::Format_RGBA8888_Premultiplied);
  const auto row = static_cast<std::size_t>(rgba.width()) * 4;
  // Packed: an image over someone's buffer may have padded lines, and may
  // not outlive the call as the job does after a timeout.
  std::vector<std::byte> packed(row * static_cast<std::size_t>(rgba.height()));
  for (int y = 0; y < rgba.height(); ++y) {
    std::memcpy(std::span(packed)
                    .subspan(static_cast<std::size_t>(y) * row, row)
                    .data(),
                rgba.constScanLine(y), row);
  }
  const auto kept =
      std::make_shared<const std::vector<std::byte>>(std::move(packed));
  auto blocks =
      run({{.pixels = *kept, .width = rgba.width(), .height = rgba.height()}},
          kept);
  if (!blocks) return std::unexpected(blocks.error());
  std::vector<owl::texture::Level> levels;
  levels.push_back({.width = static_cast<std::uint32_t>(rgba.width()),
                    .height = static_cast<std::uint32_t>(rgba.height()),
                    .bytes = std::move(blocks->front())});
  return owl::texture::KtxTex{owl::texture::Gpu::kAstc4x4, std::move(levels)};
}

std::expected<owl::texture::KtxTex, QString> GpuAstc::encodePyramid(
    owl::image::Pixels pixels) {
  if (pixels.empty()) return std::unexpected(QStringLiteral("no pixels"));
  const auto pyramid = std::make_shared<const std::vector<owl::image::Pixels>>(
      owl::texture::pyramid(std::move(pixels)));
  std::vector<Picture> pictures;
  pictures.reserve(pyramid->size());
  for (const owl::image::Pixels& level : *pyramid) {
    // Rows packed: every level comes from Pixels::make().
    const auto bytes =
        level.stride * static_cast<std::size_t>(level.size.height);
    pictures.push_back({.pixels = std::span(level.data.get(), bytes),
                        .width = level.size.width,
                        .height = level.size.height});
  }
  auto blocks = run(pictures, pyramid);
  if (!blocks) return std::unexpected(blocks.error());
  std::vector<owl::texture::Level> levels;
  levels.reserve(pictures.size());
  for (std::size_t i = 0; i < pictures.size(); ++i) {
    levels.push_back({.width = static_cast<std::uint32_t>(pictures[i].width),
                      .height = static_cast<std::uint32_t>(pictures[i].height),
                      .bytes = std::move((*blocks)[i])});
  }
  return owl::texture::KtxTex{owl::texture::Gpu::kAstc4x4, std::move(levels)};
}

}  // namespace owl::media::thumbs
