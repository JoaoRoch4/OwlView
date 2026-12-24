// SPDX-License-Identifier: BSD-3-Clause

#ifndef SIDEREADER_H
#define SIDEREADER_H

#include <memory>
#include <utility>

#include "softframes.h"
#include "streamfetch.h"

namespace owl::media::thumbs {

/** A video still coming from the web, for FFmpeg. */
class SideReader : public SoftFrames::Reader {
 public:
  explicit SideReader(std::shared_ptr<owl::connection::web::StreamSide> side)
      : side_(std::move(side)) {}
  [[nodiscard]] qint64 size() const override { return side_->size(); }
  qint64 read(qint64 at, char* to, qint64 most) override {
    return side_->read(at, to, most);
  }

 private:
  std::shared_ptr<owl::connection::web::StreamSide> side_;
};

}  // namespace owl::media::thumbs

#endif  // SIDEREADER_H
