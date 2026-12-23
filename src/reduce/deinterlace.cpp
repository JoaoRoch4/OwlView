// SPDX-License-Identifier: MIT

#include "deinterlace.hpp"

extern "C" {
#include <libavfilter/avfilter.h>
#include <libavfilter/buffersink.h>
#include <libavfilter/buffersrc.h>
#include <libavutil/mem.h>
}

#ifdef __ANDROID__
#include <dlfcn.h>

#include <bit>
#endif

#include <string>
#include <utility>

namespace vreduce {

namespace {

Error filter_error(const std::string& what, int err = 0) {
  return Error{Stage::scale, err < 0 ? what + ": " + av_error_text(err) : what};
}

/** What is used of libavfilter, by its own names. */
struct Library {
  decltype(&::avfilter_graph_alloc) avfilter_graph_alloc;
  decltype(&::avfilter_graph_free) avfilter_graph_free;
  decltype(&::avfilter_graph_alloc_filter) avfilter_graph_alloc_filter;
  decltype(&::avfilter_graph_create_filter) avfilter_graph_create_filter;
  decltype(&::avfilter_graph_config) avfilter_graph_config;
  decltype(&::avfilter_get_by_name) avfilter_get_by_name;
  decltype(&::avfilter_init_str) avfilter_init_str;
  decltype(&::avfilter_link) avfilter_link;
  decltype(&::av_buffersrc_parameters_alloc) av_buffersrc_parameters_alloc;
  decltype(&::av_buffersrc_parameters_set) av_buffersrc_parameters_set;
  decltype(&::av_buffersrc_add_frame_flags) av_buffersrc_add_frame_flags;
  decltype(&::av_buffersink_get_frame) av_buffersink_get_frame;
  decltype(&::av_buffersink_get_time_base) av_buffersink_get_time_base;
};

#ifdef __ANDROID__

/** False when the library hasn't it. */
template <typename Function>
bool find(void* library, const char* name, Function& function) {
  // dlsym gives every symbol as a void*.
  function = std::bit_cast<Function>(dlsym(library, name));
  return function != nullptr;
}

/** Never closed: a graph of another conversion may be using it. */
const Library* load() {
  static const Library* const loaded = []() -> const Library* {
    void* const file = dlopen("libavfilter.so", RTLD_NOW | RTLD_LOCAL);
    if (!file) return nullptr;
    static Library l{};
    const bool whole =
        find(file, "avfilter_graph_alloc", l.avfilter_graph_alloc) &&
        find(file, "avfilter_graph_free", l.avfilter_graph_free) &&
        find(file, "avfilter_graph_alloc_filter",
             l.avfilter_graph_alloc_filter) &&
        find(file, "avfilter_graph_create_filter",
             l.avfilter_graph_create_filter) &&
        find(file, "avfilter_graph_config", l.avfilter_graph_config) &&
        find(file, "avfilter_get_by_name", l.avfilter_get_by_name) &&
        find(file, "avfilter_init_str", l.avfilter_init_str) &&
        find(file, "avfilter_link", l.avfilter_link) &&
        find(file, "av_buffersrc_parameters_alloc",
             l.av_buffersrc_parameters_alloc) &&
        find(file, "av_buffersrc_parameters_set",
             l.av_buffersrc_parameters_set) &&
        find(file, "av_buffersrc_add_frame_flags",
             l.av_buffersrc_add_frame_flags) &&
        find(file, "av_buffersink_get_frame", l.av_buffersink_get_frame) &&
        find(file, "av_buffersink_get_time_base",
             l.av_buffersink_get_time_base);
    return whole ? &l : nullptr;
  }();
  return loaded;
}

#else

const Library* load() {
  static constexpr Library kLinked{&::avfilter_graph_alloc,
                                   &::avfilter_graph_free,
                                   &::avfilter_graph_alloc_filter,
                                   &::avfilter_graph_create_filter,
                                   &::avfilter_graph_config,
                                   &::avfilter_get_by_name,
                                   &::avfilter_init_str,
                                   &::avfilter_link,
                                   &::av_buffersrc_parameters_alloc,
                                   &::av_buffersrc_parameters_set,
                                   &::av_buffersrc_add_frame_flags,
                                   &::av_buffersink_get_frame,
                                   &::av_buffersink_get_time_base};
  return &kLinked;
}

#endif

}  // namespace

void Deinterlacer::Free::operator()(AVFilterGraph* graph) const {
  load()->avfilter_graph_free(&graph);
}

std::expected<Deinterlacer, Error> Deinterlacer::open(const AVFrame& like,
                                                      AVRational time_base,
                                                      bool every_field,
                                                      int threads) {
  const Library* const lib = load();
  if (!lib) return std::unexpected(filter_error("no libavfilter"));
  Deinterlacer d;
  d.width_ = like.width;
  d.height_ = like.height;
  d.format_ = like.format;
  d.graph_.reset(lib->avfilter_graph_alloc());
  AVFilterGraph* const graph = d.graph_.get();
  if (!graph) return std::unexpected(filter_error("no filter graph"));
  graph->nb_threads = threads;

  // The source takes its frames' description before it starts.
  d.in_ = lib->avfilter_graph_alloc_filter(
      graph, lib->avfilter_get_by_name("buffer"), "in");
  if (!d.in_) return std::unexpected(filter_error("no buffer filter"));
  AVBufferSrcParameters* const like_it = lib->av_buffersrc_parameters_alloc();
  if (!like_it) return std::unexpected(filter_error("no memory"));
  like_it->format = like.format;
  like_it->width = like.width;
  like_it->height = like.height;
  like_it->time_base = time_base;
  like_it->sample_aspect_ratio = like.sample_aspect_ratio;
  like_it->color_space = like.colorspace;
  like_it->color_range = like.color_range;
  int r = lib->av_buffersrc_parameters_set(d.in_, like_it);
  av_free(like_it);
  if (r >= 0) r = lib->avfilter_init_str(d.in_, nullptr);
  if (r < 0) return std::unexpected(filter_error("filter input", r));

  const std::string options = std::string("mode=") +
                              (every_field ? "send_field" : "send_frame") +
                              ":parity=auto:deint=interlaced";
  AVFilterContext* whole = nullptr;
  r = lib->avfilter_graph_create_filter(
      &whole, lib->avfilter_get_by_name("bwdif"), "whole", options.c_str(),
      nullptr, graph);
  if (r >= 0) {
    r = lib->avfilter_graph_create_filter(
        &d.out_, lib->avfilter_get_by_name("buffersink"), "out", nullptr,
        nullptr, graph);
  }
  if (r >= 0) r = lib->avfilter_link(d.in_, 0, whole, 0);
  if (r >= 0) r = lib->avfilter_link(whole, 0, d.out_, 0);
  if (r >= 0) r = lib->avfilter_graph_config(graph, nullptr);
  if (r < 0) return std::unexpected(filter_error("deinterlacer", r));
  return d;
}

std::expected<std::vector<Frame>, Error> Deinterlacer::run(
    const AVFrame* frame) {
  const Library* const lib = load();
  int r = 0;
  if (frame) {
    Frame in = make_frame();
    r = av_frame_ref(in.get(), frame);
    in->pts = frame->best_effort_timestamp;
    if (r >= 0) r = lib->av_buffersrc_add_frame_flags(in_, in.get(), 0);
  } else {
    r = lib->av_buffersrc_add_frame_flags(in_, nullptr, 0);
  }
  if (r < 0) return std::unexpected(filter_error("deinterlacer", r));
  std::vector<Frame> out;
  for (;;) {
    Frame f = make_frame();
    r = lib->av_buffersink_get_frame(out_, f.get());
    if (r == AVERROR(EAGAIN) || r == AVERROR_EOF) return out;
    if (r < 0) return std::unexpected(filter_error("deinterlacer", r));
    f->time_base = lib->av_buffersink_get_time_base(out_);
    f->best_effort_timestamp = f->pts;
    out.push_back(std::move(f));
  }
}

}  // namespace vreduce
