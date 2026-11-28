// SPDX-License-Identifier: BSD-3-Clause

package com.example.qtmediaplayer

import android.graphics.Bitmap
import android.graphics.ColorSpace
import android.graphics.ImageDecoder
import java.nio.ByteBuffer

// HEIC/HEIF pictures (iPhones', many Android cameras') through Android's own
// decoder, for src/heifhandler.cpp (2026-10-20, the user's choice over
// libheif): ImageDecoder reads HEIF since Android 9, in hardware where the
// phone can, and turns the picture as its EXIF says. An object whose
// functions are @JvmStatic: the C++ calls size([B)[I and decode([BII[I)[B
// as HeifDecoder's static methods.
object HeifDecoder {
    // Thrown from the header listener to stop before the pixels are decoded.
    private class SizeOnly(val width: Int, val height: Int) :
        RuntimeException(null, null, false, false)

    // {width, height} as shown, from the header alone; null if unreadable.
    @JvmStatic
    fun size(data: ByteArray?): IntArray? {
        if (data == null) return null
        try {
            ImageDecoder.decodeBitmap(ImageDecoder.createSource(ByteBuffer.wrap(data))) { _, info, _ ->
                throw SizeOnly(info.size.width, info.size.height)
            }
        } catch (size: SizeOnly) {
            return intArrayOf(size.width, size.height)
        } catch (_: Exception) {
            // Not a picture Android reads.
        }
        return null
    }

    // The picture as RGBA bytes, 8 bits a channel, rows packed, at width x
    // height (0 for its own size); the size comes back in sizeOut. Null if
    // unreadable.
    @JvmStatic
    fun decode(data: ByteArray?, width: Int, height: Int, sizeOut: IntArray?): ByteArray? {
        if (data == null || sizeOut == null || sizeOut.size < 2) return null
        return try {
            var bitmap =
                ImageDecoder.decodeBitmap(ImageDecoder.createSource(ByteBuffer.wrap(data))) { decoder, _, _ ->
                    // Pixels the CPU can read, in sRGB (an HDR photo would
                    // otherwise come as 16-bit floats).
                    decoder.allocator = ImageDecoder.ALLOCATOR_SOFTWARE
                    decoder.setTargetColorSpace(ColorSpace.get(ColorSpace.Named.SRGB))
                    if (width > 0 && height > 0) decoder.setTargetSize(width, height)
                }
            if (bitmap.config != Bitmap.Config.ARGB_8888) {
                val converted = bitmap.copy(Bitmap.Config.ARGB_8888, false)
                bitmap.recycle()
                bitmap = converted
            }
            // ARGB_8888 lies in memory as R, G, B, A.
            val pixels = ByteBuffer.allocate(bitmap.byteCount)
            bitmap.copyPixelsToBuffer(pixels)
            sizeOut[0] = bitmap.width
            sizeOut[1] = bitmap.height
            bitmap.recycle()
            pixels.array()
        } catch (_: Exception) {
            null
        } catch (_: OutOfMemoryError) {
            null
        }
    }
}
