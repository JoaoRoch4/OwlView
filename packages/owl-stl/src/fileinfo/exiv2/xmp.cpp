// SPDX-License-Identifier: BSD-3-Clause

#include "xmp.h"

#include <exception>
#include <exiv2/error.hpp>
#include <exiv2/image.hpp>
#include <exiv2/properties.hpp>
#include <exiv2/types.hpp>
#include <exiv2/xmp_exiv2.hpp>
#include <mutex>

#include "stl/fileinfo/tags.h"

namespace stl::fileinfo::exiv2 {

namespace {

/**
 * Every datum of xmp as plain strings. An array's count() is its items;
 * a text's would be its length in bytes, so a text is one toString().
 */
XmpValues valuesOf(const Exiv2::XmpData& xmp) {
  XmpValues values;
  for (const Exiv2::Xmpdatum& datum : xmp) {
    std::vector<std::string>& texts = values[datum.key()];
    switch (datum.typeId()) {
      case Exiv2::xmpBag:
      case Exiv2::xmpSeq:
      case Exiv2::xmpAlt:
        for (std::size_t i = 0; i < datum.count(); ++i) {
          texts.push_back(datum.toString(i));
        }
        break;
      default:
        texts.push_back(datum.toString());
        break;
    }
  }
  return values;
}

}  // namespace

/**
 * The OwlView's tagfile.cpp registers the same namespace and prefix: Exiv2
 * keeps one registry per process, and the same pair again changes
 * nothing.
 */
void setUp() {
  static std::once_flag once;
  std::call_once(once, [] {
    Exiv2::XmpParser::initialize();
    Exiv2::XmpProperties::registerNs(std::string(kOwlXmpNamespace),
                                     std::string(kOwlXmpPrefix));
  });
}

/**
 * Never over the network: a path only (useCurl false). Exiv2 throws its
 * Error on a file it doesn't know or that is corrupt; anything else a
 * corrupt file makes it throw is caught too.
 */
std::optional<XmpValues> embeddedXmp(std::string_view path) {
  setUp();
  try {
    const Exiv2::Image::UniquePtr image =
        Exiv2::ImageFactory::open(std::string(path), /*useCurl=*/false);
    image->readMetadata();
    return valuesOf(image->xmpData());
  } catch (const Exiv2::Error&) {
    return std::nullopt;
  } catch (const std::exception&) {
    return std::nullopt;
  }
}

std::optional<XmpValues> decodeXmp(std::string_view packet) {
  setUp();
  try {
    Exiv2::XmpData xmp;
    if (Exiv2::XmpParser::decode(xmp, std::string(packet)) != 0) {
      return std::nullopt;
    }
    return valuesOf(xmp);
  } catch (const Exiv2::Error&) {
    return std::nullopt;
  } catch (const std::exception&) {
    return std::nullopt;
  }
}

std::optional<std::string> first(const XmpValues& xmp, std::string_view key) {
  const auto found = xmp.find(key);
  if (found == xmp.end() || found->second.empty() ||
      found->second.front().empty()) {
    return std::nullopt;
  }
  return found->second.front();
}

}  // namespace stl::fileinfo::exiv2
