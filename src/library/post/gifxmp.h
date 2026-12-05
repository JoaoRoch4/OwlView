// SPDX-License-Identifier: BSD-3-Clause

#ifndef GIFXMP_H
#define GIFXMP_H

#include <QByteArray>
#include <optional>

namespace owl::library::post {

// XMP inside a GIF, as the XMP specification (part 3) defines it: an
// application extension "XMP DataXMP" whose data is the packet itself, not
// split into sub-blocks, then a 258-byte "magic trailer" that lets a GIF
// reader skip it, before the GIF's own trailer (0x3B). No library writes it.

/**
 * gif with packet in its XMP extension (an old one replaced); empty if gif
 * isn't a GIF.
 */
QByteArray gifWithXmp(const QByteArray& gif, const QByteArray& packet);

/** The packet in gif's XMP extension; none if it has none. */
std::optional<QByteArray> gifXmp(const QByteArray& gif);

}  // namespace owl::library::post

#endif  // GIFXMP_H
