// SPDX-License-Identifier: MIT
// From VideoReducer (~/VideoReducer, src/progress.cpp), adapted for the app.

#include "progress.hpp"

namespace vreduce {

std::string_view name(Stage s) {
  switch (s) {
    case Stage::input:
      return "input";
    case Stage::decode:
      return "decode";
    case Stage::scale:
      return "scale";
    case Stage::encode:
      return "encode";
    case Stage::mux:
      return "mux";
  }
  return "input";
}

}  // namespace vreduce
