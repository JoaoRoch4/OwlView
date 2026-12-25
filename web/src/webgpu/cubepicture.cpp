// SPDX-License-Identifier: BSD-3-Clause

#include "cubepicture.h"

#include <emscripten/em_js.h>

#include <algorithm>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "environment.h"

EM_JS_DEPS(cubepicture, "$specialHTMLTargets,$UTF8ToString,$GL");

EM_JS(void, makeCanvas, (const char* name),
      { specialHTMLTargets[UTF8ToString(name)] = new OffscreenCanvas(1, 1); });

EM_JS(void, dropCanvas, (const char* name),
      { delete specialHTMLTargets[UTF8ToString(name)]; });

EM_JS(void, copyCanvas, (const char* name), {
  GLctx.texSubImage2D(GLctx.TEXTURE_2D, 0, 0, 0, GLctx.RGBA,
                      GLctx.UNSIGNED_BYTE,
                      specialHTMLTargets[UTF8ToString(name)]);
});

namespace owl::shell {

namespace {

/** cube.wgsl's six faces of 11 by 11 quads. */
constexpr std::uint32_t kCubeVertices = 6 * 11 * 11 * 6;
constexpr std::uint32_t kQuadVertices = 6;
constexpr std::uint32_t kPieces = CubePicture::kPieces;

QString textOf(std::string_view said) {
  return QString::fromUtf8(said.data(), static_cast<qsizetype>(said.size()));
}

/** A level of a picture, RGBA8. */
struct Level {
  std::uint32_t width;
  std::uint32_t height;
  std::span<const std::byte> bytes;
};

wgpu::TextureView textureOf(const wgpu::Device& device,
                            std::span<const Level> levels) {
  const wgpu::TextureDescriptor wanted{
      .usage = wgpu::TextureUsage::TextureBinding | wgpu::TextureUsage::CopyDst,
      .size = {levels.front().width, levels.front().height},
      .format = wgpu::TextureFormat::RGBA8Unorm,
      .mipLevelCount = static_cast<std::uint32_t>(levels.size())};
  const wgpu::Texture texture = device.CreateTexture(&wanted);
  std::uint32_t at = 0;
  for (const Level& level : levels) {
    const wgpu::TexelCopyTextureInfo to{.texture = texture, .mipLevel = at++};
    const wgpu::TexelCopyBufferLayout rows{.bytesPerRow = 4 * level.width,
                                           .rowsPerImage = level.height};
    const wgpu::Extent3D size{level.width, level.height};
    device.GetQueue().WriteTexture(&to, level.bytes.data(), level.bytes.size(),
                                   &rows, &size);
  }
  return texture.CreateView();
}

wgpu::RenderPassColorAttachment onto(const wgpu::TextureView& view) {
  return {.view = view,
          .loadOp = wgpu::LoadOp::Clear,
          .storeOp = wgpu::StoreOp::Store,
          .clearValue = {0, 0, 0, 0}};
}

}  // namespace

void CubePicture::ask(std::function<void(std::shared_ptr<CubePicture>)> got,
                      const Failed& failed) {
  wgpu::Instance instance = wgpu::CreateInstance();
  // Compatibility: what a phone of OpenGL ES 3.1 can do is enough here.
  const wgpu::RequestAdapterOptions any{.featureLevel =
                                            wgpu::FeatureLevel::Compatibility};
  instance.RequestAdapter(
      &any, wgpu::CallbackMode::AllowSpontaneous,
      [instance, got = std::move(got), failed](
          wgpu::RequestAdapterStatus status, const wgpu::Adapter& adapter,
          wgpu::StringView why) {
        if (status != wgpu::RequestAdapterStatus::Success) {
          return failed(textOf(why));
        }
        wgpu::DeviceDescriptor wanted;
        wanted.SetDeviceLostCallback(
            wgpu::CallbackMode::AllowSpontaneous,
            [failed](const wgpu::Device&, wgpu::DeviceLostReason reason,
                     wgpu::StringView how) {
              // Destroyed: by ~CubePicture.
              if (reason != wgpu::DeviceLostReason::Destroyed) {
                failed(textOf(how));
              }
            });
        // A mistake of this file's or of cube.wgsl's.
        wanted.SetUncapturedErrorCallback(
            [](const wgpu::Device&, wgpu::ErrorType, wgpu::StringView what) {
              qWarning("shell: cube: Error %s", qPrintable(textOf(what)));
            });
        adapter.RequestDevice(
            &wanted, wgpu::CallbackMode::AllowSpontaneous,
            [instance, adapter, got, failed](wgpu::RequestDeviceStatus answer,
                                             wgpu::Device device,
                                             wgpu::StringView reason) {
              if (answer != wgpu::RequestDeviceStatus::Success) {
                return failed(textOf(reason));
              }
              got(std::shared_ptr<CubePicture>(
                  new CubePicture(instance, adapter, std::move(device))));
            });
      });
}

CubePicture::CubePicture(wgpu::Instance instance, wgpu::Adapter adapter,
                         wgpu::Device device)
    : instance_(std::move(instance)),
      adapter_(std::move(adapter)),
      device_(std::move(device)) {
  static int made = 0;
  name_ = "!cube" + std::to_string(++made);
  makeCanvas(name_.c_str());
  wgpu::EmscriptenSurfaceSourceCanvasHTMLSelector selector;
  selector.selector = name_.c_str();
  const wgpu::SurfaceDescriptor wanted{.nextInChain = &selector};
  canvas_ = instance_.CreateSurface(&wanted);
  // The first is the one the browser likes best.
  wgpu::SurfaceCapabilities can;
  canvas_.GetCapabilities(adapter_, &can);
  format_ = can.formats[0];
  makeLayouts();
}

CubePicture::~CubePicture() {
  canvas_.Unconfigure();
  dropCanvas(name_.c_str());
  // Its textures and buffers with it, now.
  device_.Destroy();
}

void CubePicture::makeLayouts() {
  constexpr wgpu::ShaderStage kBoth =
      wgpu::ShaderStage::Vertex | wgpu::ShaderStage::Fragment;
  std::array<wgpu::BindGroupLayoutEntry, 2> of_world;
  of_world[0] = {.binding = 0,
                 .visibility = kBoth,
                 .buffer = {.type = wgpu::BufferBindingType::Uniform,
                            .minBindingSize = sizeof(World)}};
  of_world[1] = {.binding = 1,
                 .visibility = wgpu::ShaderStage::Fragment,
                 .sampler = {.type = wgpu::SamplerBindingType::Filtering}};
  const wgpu::BindGroupLayoutDescriptor world_wanted{
      .entryCount = of_world.size(), .entries = of_world.data()};
  world_layout_ = device_.CreateBindGroupLayout(&world_wanted);

  std::array<wgpu::BindGroupLayoutEntry, 5> of_pictures;
  for (std::uint32_t at = 0; at < of_pictures.size(); ++at) {
    of_pictures[at] = {
        .binding = at,
        .visibility = wgpu::ShaderStage::Fragment,
        .texture = {.sampleType = wgpu::TextureSampleType::Float}};
  }
  const wgpu::BindGroupLayoutDescriptor pictures_wanted{
      .entryCount = of_pictures.size(), .entries = of_pictures.data()};
  pictures_layout_ = device_.CreateBindGroupLayout(&pictures_wanted);

  const wgpu::BufferDescriptor buffer{
      .usage = wgpu::BufferUsage::Uniform | wgpu::BufferUsage::CopyDst,
      .size = sizeof(World)};
  world_ = device_.CreateBuffer(&buffer);
  const wgpu::SamplerDescriptor smooth{
      .magFilter = wgpu::FilterMode::Linear,
      .minFilter = wgpu::FilterMode::Linear,
      .mipmapFilter = wgpu::MipmapFilterMode::Linear};
  sampler_ = device_.CreateSampler(&smooth);
  std::array<wgpu::BindGroupEntry, 2> bound;
  bound[0] = {.binding = 0, .buffer = world_};
  bound[1] = {.binding = 1, .sampler = sampler_};
  const wgpu::BindGroupDescriptor group{.layout = world_layout_,
                                        .entryCount = bound.size(),
                                        .entries = bound.data()};
  world_bound_ = device_.CreateBindGroup(&group);
}

void CubePicture::prepare(const QByteArray& shaders, const Stone& stone,
                          const std::function<void()>& ready,
                          const Failed& failed) {
  color_ = pyramidOf(stone.color);
  normal_ = pyramidOf(stone.normal);
  arm_ = pyramidOf(stone.arm);

  wgpu::ShaderSourceWGSL source;
  source.code = std::string_view(shaders.constData(),
                                 static_cast<std::size_t>(shaders.size()));
  const wgpu::ShaderModuleDescriptor text{.nextInChain = &source};
  const wgpu::ShaderModule module = device_.CreateShaderModule(&text);

  const std::array groups{world_layout_, pictures_layout_};
  const wgpu::PipelineLayoutDescriptor layout_wanted{
      .bindGroupLayoutCount = groups.size(), .bindGroupLayouts = groups.data()};
  const wgpu::PipelineLayout layout =
      device_.CreatePipelineLayout(&layout_wanted);
  // The confetti is drawn into behind_ too, where that can't be bound.
  const wgpu::PipelineLayoutDescriptor alone_wanted{
      .bindGroupLayoutCount = 1, .bindGroupLayouts = groups.data()};
  const wgpu::PipelineLayout alone =
      device_.CreatePipelineLayout(&alone_wanted);

  struct Shaders {
    const char* vertex;
    const char* fragment;
    wgpu::CullMode cull;
    bool pictures;
  };
  // In Step's order.
  constexpr std::array<Shaders, kSteps> kShaders{{
      {"ground", "groundPixel", wgpu::CullMode::None, true},
      {"piece", "piecePixel", wgpu::CullMode::None, false},
      {"cube", "stonePixel", wgpu::CullMode::Back, true},
      {"cube", "glassPixel", wgpu::CullMode::Back, true},
      {"shadow", "shadowPixel", wgpu::CullMode::None, false},
  }};
  // Their colours come multiplied by their alpha.
  constexpr wgpu::BlendComponent kOver{
      .operation = wgpu::BlendOperation::Add,
      .srcFactor = wgpu::BlendFactor::One,
      .dstFactor = wgpu::BlendFactor::OneMinusSrcAlpha};
  const wgpu::BlendState over{.color = kOver, .alpha = kOver};
  const wgpu::ColorTargetState target{.format = format_, .blend = &over};
  missing_ = kSteps;
  for (std::size_t step = 0; step < kSteps; ++step) {
    const Shaders& of = kShaders[step];
    const wgpu::FragmentState fragment{.module = module,
                                       .entryPoint = of.fragment,
                                       .targetCount = 1,
                                       .targets = &target};
    const wgpu::RenderPipelineDescriptor wanted{
        .layout = of.pictures ? layout : alone,
        .vertex = {.module = module, .entryPoint = of.vertex},
        .primitive = {.cullMode = of.cull},
        .fragment = &fragment};
    device_.CreateRenderPipelineAsync(
        &wanted, wgpu::CallbackMode::AllowSpontaneous,
        [self = shared_from_this(), step, ready, failed](
            wgpu::CreatePipelineAsyncStatus status,
            wgpu::RenderPipeline pipeline, wgpu::StringView why) {
          if (status != wgpu::CreatePipelineAsyncStatus::Success) {
            return failed(textOf(why));
          }
          self->steps_[step] = std::move(pipeline);
          if (--self->missing_ == 0) ready();
        });
  }
}

wgpu::TextureView CubePicture::pyramidOf(QImage picture) const {
  std::vector<QImage> held;
  while (true) {
    held.push_back(picture.convertToFormat(QImage::Format_RGBA8888));
    if (picture.width() == 1 && picture.height() == 1) break;
    picture = picture.scaled(std::max(1, picture.width() / 2),
                             std::max(1, picture.height() / 2),
                             Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
  }
  std::vector<Level> levels;
  levels.reserve(held.size());
  for (const QImage& level : held) {
    levels.push_back({.width = static_cast<std::uint32_t>(level.width()),
                      .height = static_cast<std::uint32_t>(level.height()),
                      .bytes = std::as_bytes(std::span(
                          level.constBits(),
                          static_cast<std::size_t>(level.sizeInBytes())))});
  }
  return textureOf(device_, levels);
}

void CubePicture::setPlace(const presentation::demo::Environment& place) {
  std::vector<Level> levels;
  levels.reserve(place.levels.size());
  for (const auto& level : place.levels) {
    levels.push_back({.width = static_cast<std::uint32_t>(level.width),
                      .height = static_cast<std::uint32_t>(level.height),
                      .bytes = level.bytes});
  }
  place_ = textureOf(device_, levels);
  if (behind_) bindPictures();
}

void CubePicture::bindPictures() {
  const std::array views{place_, color_, normal_, arm_, behind_};
  std::array<wgpu::BindGroupEntry, views.size()> bound;
  for (std::uint32_t at = 0; at < bound.size(); ++at) {
    bound[at] = {.binding = at, .textureView = views[at]};
  }
  const wgpu::BindGroupDescriptor group{.layout = pictures_layout_,
                                        .entryCount = bound.size(),
                                        .entries = bound.data()};
  pictures_bound_ = device_.CreateBindGroup(&group);
}

void CubePicture::resize(QSize pixels) {
  pixels_ = pixels;
  const wgpu::SurfaceConfiguration canvas{
      .device = device_,
      .format = format_,
      .width = static_cast<std::uint32_t>(pixels.width()),
      .height = static_cast<std::uint32_t>(pixels.height()),
      .alphaMode = wgpu::CompositeAlphaMode::Opaque};
  canvas_.Configure(&canvas);
  // Half the pixels are enough: the glass bends it anyway.
  const auto half = [](int side) {
    return static_cast<std::uint32_t>(std::max(1, side / 2));
  };
  const wgpu::TextureDescriptor behind{
      .usage = wgpu::TextureUsage::RenderAttachment |
               wgpu::TextureUsage::TextureBinding,
      .size = {half(pixels.width()), half(pixels.height())},
      .format = format_};
  behind_ = device_.CreateTexture(&behind).CreateView();
  bindPictures();
}

void CubePicture::draw(const World& world, std::uint32_t behind, QSize pixels) {
  if (pixels != pixels_) resize(pixels);
  const wgpu::Queue queue = device_.GetQueue();
  queue.WriteBuffer(world_, 0, &world, sizeof(world));
  const wgpu::CommandEncoder encoder = device_.CreateCommandEncoder();
  const bool glass = world.sunlight[3] > 0;
  if (glass) {
    const wgpu::RenderPassColorAttachment to = onto(behind_);
    const wgpu::RenderPassDescriptor wanted{.colorAttachmentCount = 1,
                                            .colorAttachments = &to};
    const wgpu::RenderPassEncoder pass = encoder.BeginRenderPass(&wanted);
    pass.SetPipeline(steps_[kPiece]);
    pass.SetBindGroup(0, world_bound_);
    pass.Draw(kQuadVertices, behind);
    pass.End();
  }

  wgpu::SurfaceTexture canvas;
  canvas_.GetCurrentTexture(&canvas);
  const wgpu::RenderPassColorAttachment to = onto(canvas.texture.CreateView());
  const wgpu::RenderPassDescriptor wanted{.colorAttachmentCount = 1,
                                          .colorAttachments = &to};
  const wgpu::RenderPassEncoder pass = encoder.BeginRenderPass(&wanted);
  pass.SetBindGroup(0, world_bound_);
  pass.SetBindGroup(1, pictures_bound_);
  const auto step = [&](Step which, std::uint32_t vertices,
                        std::uint32_t instances = 1, std::uint32_t first = 0) {
    pass.SetPipeline(steps_[which]);
    pass.Draw(vertices, instances, 0, first);
  };
  // No depth buffer: the order does its work (CubeWorld::order).
  step(kGround, kQuadVertices);
  step(kPiece, kQuadVertices, behind);
  step(glass ? kGlass : kStone, kCubeVertices);
  step(kShadow, kQuadVertices, kPieces);
  step(kPiece, kQuadVertices, kPieces - behind, behind);
  pass.End();
  const wgpu::CommandBuffer commands = encoder.Finish();
  queue.Submit(1, &commands);
  ++waiting_;
  queue.OnSubmittedWorkDone(
      wgpu::CallbackMode::AllowSpontaneous,
      [self = weak_from_this()](wgpu::QueueWorkDoneStatus, wgpu::StringView) {
        if (const auto still = self.lock()) --still->waiting_;
      });
}

void CubePicture::copy() const { copyCanvas(name_.c_str()); }

}  // namespace owl::shell
