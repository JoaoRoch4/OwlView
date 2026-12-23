// SPDX-License-Identifier: BSD-3-Clause
#include "gpuastc.h"

#include <owl/async/future.h>
#include <owl/glesk/glesk.h>

#include <QFile>
#include <QImage>
#include <QString>
#include <algorithm>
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

/** A shader's name in the resources (CMakeLists.txt, "shaders"). */
constexpr auto kEncode = "astc4x4.comp.gles";
/** The one that makes a pyramid's next level. */
constexpr auto kHalve = "halve.comp.gles";
/** Their workgroup: 8 x 8 blocks, or pixels (the shaders' local_size). */
constexpr std::uint32_t kGroup = 8;
/**
 * On the GPU for longer than this is a hang: logged, and no encoder until it
 * comes back. The slowest page seen on the Adreno 610 took 1.2 s
 * (2048x1152, 2026-12-22).
 */
constexpr std::chrono::milliseconds kHung{5000};
/** What a caller waits for its blocks, the ones queued before it included. */
constexpr std::chrono::seconds kPatience{15};

/**
 * Either shader's push constants: the picture, and the columns and rows it
 * makes of it (blocks, or the next level's pixels).
 */
struct Push {
  std::uint32_t width;
  std::uint32_t height;
  std::uint32_t columns;
  std::uint32_t rows;
};
static_assert(sizeof(Push) == 16);

using Pipeline = owl::gl::pipeline<owl::gl::kind::compute>;

/** The shaders linked, held by the worker until its thread stops. */
struct Pipelines {
  Pipeline* encode = nullptr;
  Pipeline* halve = nullptr;
};

/** What the encoder's first job finds out about its GPU. */
struct Made {
  Pipelines pipelines;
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

/** The text of the shader name, or empty. */
std::string sourceOf(const char* name) {
  QFile file(QStringLiteral(":/shaders/") + QString::fromLatin1(name));
  if (!file.open(QIODevice::ReadOnly)) return {};
  return file.readAll().toStdString();
}

/** The shader name linked and held by worker. On the GPU's thread. */
owl::gl::Result<Pipeline*> linked(owl::glesk::Worker& worker,
                                  std::string source, const char* name) {
  auto shader = owl::gl::shader<owl::gl::Stage::compute>::from_text(
      std::move(source), name);
  if (!shader) return std::unexpected(shader.error());
  auto pipeline = Pipeline::create({.shader = *shader, .name = name});
  if (!pipeline) return std::unexpected(pipeline.error());
  return &worker.hold(std::move(*pipeline));
}

/** The shaders linked, and what the GPU says it is. On the GPU's thread. */
owl::gl::Result<Made> prepare(owl::glesk::Worker& worker, std::string encode,
                              std::string halve) {
  const auto encoder = linked(worker, std::move(encode), kEncode);
  if (!encoder) return std::unexpected(encoder.error());
  const auto halver = linked(worker, std::move(halve), kHalve);
  if (!halver) return std::unexpected(halver.error());
  GLint largest = 0;
  glGetIntegerv(GL_MAX_SHADER_STORAGE_BLOCK_SIZE, &largest);
  const auto text = [](GLenum name) {
    const GLubyte* value = glGetString(name);
    // glGetString's bytes are chars
    return value != nullptr ? std::string(std::bit_cast<const char*>(value))
                            : std::string("?");
  };
  return Made{.pipelines = {.encode = *encoder, .halve = *halver},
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

/** pipeline over from's pixels, push.columns x push.rows of it into to. */
owl::gl::Result<void> dispatch(const Pipeline& pipeline, const char* input,
                               const owl::gl::Buffer& from, const char* output,
                               const owl::gl::Buffer& to, const Push& push) {
  return owl::gl::use(pipeline)
      .bind(input, from)
      .bind(output, to)
      .push(push)
      .dispatch((push.columns + kGroup - 1) / kGroup,
                (push.rows + kGroup - 1) / kGroup);
}

/** A level on the GPU: its size, and its blocks to read back. */
struct Encoded {
  std::uint32_t width;
  std::uint32_t height;
  owl::gl::Buffer blocks;
};

/** pixels (width x height) as blocks. On the GPU's thread. */
owl::gl::Result<Encoded> encoded(const Pipeline& pipeline,
                                 const owl::gl::Buffer& pixels,
                                 std::uint32_t width, std::uint32_t height) {
  const Push push{.width = width,
                  .height = height,
                  .columns = (width + 3) / 4,
                  .rows = (height + 3) / 4};
  auto blocks = owl::gl::Buffer::create(
      {.size = std::size_t{push.columns} * push.rows * 16,
       .usage = owl::gl::Usage::readback});
  if (!blocks) return std::unexpected(blocks.error());
  const auto ran =
      dispatch(pipeline, "pixels", pixels, "blocks", *blocks, push);
  if (!ran) return std::unexpected(ran.error());
  return Encoded{
      .width = width, .height = height, .blocks = std::move(*blocks)};
}

}  // namespace

/**
 * The GPU's thread and what its first job made. Written once, by gl(): read
 * without the lock after that.
 */
struct GpuAstc::Gl {
  std::unique_ptr<owl::glesk::GpuThread> thread;
  Pipelines pipelines; /**< For the thread's jobs only. */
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
  std::string encode = sourceOf(kEncode);
  std::string halve = sourceOf(kHalve);
  if (encode.empty() || halve.empty()) {
    return fail(QStringLiteral("no shader in the resources"));
  }
  auto thread =
      owl::glesk::GpuThread::create({.name = "astc",
                                     .gpu_timeout = kHung,
                                     .context = {.on_message = &toLog}});
  if (!thread) return fail(QString::fromStdString(thread.error().report()));
  auto made = ask<Made>(
      **thread,
      [encode = std::move(encode),
       halve = std::move(halve)](owl::glesk::Worker& worker) {
        return prepare(worker, encode, halve);
      },
      [](Made found) { return found; });
  if (!made) return fail(made.error());
  owl::core::applog::info(owl::core::applog::kMedia,
                          "gpu astc: encoder on {} ({}), buffers up to {} MB",
                          made->renderer, made->version, made->largest >> 20);
  gl_ = std::make_unique<Gl>(Gl{.thread = std::move(*thread),
                                .pipelines = made->pipelines,
                                .largest = made->largest});
  return gl_.get();
}

std::expected<std::vector<std::byte>, QString> GpuAstc::encode(
    std::span<const std::byte> pixels, int width, int height) {
  auto kept = std::make_shared<const std::vector<std::byte>>(pixels.begin(),
                                                             pixels.end());
  auto levels = run({.pixels = *kept, .width = width, .height = height}, kept);
  if (!levels) return std::unexpected(levels.error());
  return std::move(levels->front().bytes);
}

/**
 * The pixels in a storage buffer and a dispatch for its blocks; for a
 * pyramid, a dispatch more for each level's pixels, from the buffer of the
 * level before. The blocks are read back once the GPU is past the last
 * dispatch, so there is one wait and not one for every level (nine at
 * 256x192).
 */
std::expected<std::vector<owl::texture::Level>, QString> GpuAstc::run(
    Picture picture, std::shared_ptr<const void> owner) {
  Gl* const encoder = gl();
  if (encoder == nullptr) return std::unexpected(QStringLiteral("no encoder"));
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
  using Levels = std::vector<Encoded>;
  auto work = [picture, owner = std::move(owner),
               with = encoder->pipelines]() -> owl::gl::Result<Levels> {
    auto width = static_cast<std::uint32_t>(picture.width);
    auto height = static_cast<std::uint32_t>(picture.height);
    // Each level's pixels are deleted once the next one's are asked for: GL
    // keeps them until their dispatches ran.
    auto pixels = owl::gl::Buffer::create({.size = picture.pixels.size(),
                                           .usage = owl::gl::Usage::storage,
                                           .data = picture.pixels});
    if (!pixels) return std::unexpected(pixels.error());
    Levels made;
    while (true) {
      auto level = encoded(*with.encode, *pixels, width, height);
      if (!level) return std::unexpected(level.error());
      made.push_back(std::move(*level));
      if (!picture.pyramid || (width == 1 && height == 1)) return made;
      // GL's rule for the next level: half, rounded down, at least 1.
      const Push push{.width = width,
                      .height = height,
                      .columns = std::max(width / 2, 1U),
                      .rows = std::max(height / 2, 1U)};
      auto next = owl::gl::Buffer::create(
          {.size = std::size_t{push.columns} * push.rows * 4,
           .usage = owl::gl::Usage::storage});
      if (!next) return std::unexpected(next.error());
      const auto ran =
          dispatch(*with.halve, "wide", *pixels, "halved", *next, push);
      if (!ran) return std::unexpected(ran.error());
      pixels = std::move(next);
      width = push.columns;
      height = push.rows;
    }
  };
  using Out = std::vector<owl::texture::Level>;
  return ask<Out>(*encoder->thread, std::move(work), [](const Levels& made) {
    Out out;
    out.reserve(made.size());
    for (const Encoded& level : made) {
      out.push_back({.width = level.width,
                     .height = level.height,
                     .bytes = level.blocks.read()});
    }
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
  auto levels = run(
      {.pixels = *kept, .width = rgba.width(), .height = rgba.height()}, kept);
  if (!levels) return std::unexpected(levels.error());
  return owl::texture::KtxTex{owl::texture::Gpu::kAstc4x4, std::move(*levels)};
}

std::expected<owl::texture::KtxTex, QString> GpuAstc::encodePyramid(
    owl::image::Pixels pixels) {
  if (pixels.empty()) return std::unexpected(QStringLiteral("no pixels"));
  const auto kept =
      std::make_shared<const owl::image::Pixels>(std::move(pixels));
  // Rows packed, as Pixels::make() lays them; run() refuses any other size.
  const auto bytes = kept->stride * static_cast<std::size_t>(kept->size.height);
  auto levels = run({.pixels = std::span(kept->data.get(), bytes),
                     .width = kept->size.width,
                     .height = kept->size.height,
                     .pyramid = true},
                    kept);
  if (!levels) return std::unexpected(levels.error());
  return owl::texture::KtxTex{owl::texture::Gpu::kAstc4x4, std::move(*levels)};
}

}  // namespace owl::media::thumbs
