// SPDX-License-Identifier: MIT
// From VideoReducer (~/VideoReducer, src/av.cpp), adapted for the app.

#include "av.hpp"

namespace vreduce {

Packet make_packet() { return Packet(av_packet_alloc()); }

Frame make_frame() { return Frame(av_frame_alloc()); }

std::string av_error_text(int err) {
  char buf[AV_ERROR_MAX_STRING_SIZE] = {};
  av_strerror(err, buf, sizeof buf);
  return buf;
}

}  // namespace vreduce
