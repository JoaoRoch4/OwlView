// SPDX-License-Identifier: BSD-3-Clause

package com.example.qtmediaplayer;

import android.graphics.Bitmap;
import android.graphics.ColorSpace;
import android.graphics.ImageDecoder;

import java.nio.ByteBuffer;

// HEIC/HEIF pictures (iPhones', many Android cameras') through Android's own
// decoder, for src/heifhandler.cpp (2026-10-20, the user's choice over
// libheif): ImageDecoder reads HEIF since Android 9, in hardware where the
// phone can, and turns the picture as its EXIF says.
public final class HeifDecoder {
    private HeifDecoder() {}

    // Thrown from the header listener to stop before the pixels are decoded.
    private static final class SizeOnly extends RuntimeException {
        final int width;
        final int height;

        SizeOnly(int width, int height) {
            super(null, null, false, false);
            this.width = width;
            this.height = height;
        }
    }

    // {width, height} as shown, from the header alone; null if unreadable.
    public static int[] size(byte[] data) {
        try {
            ImageDecoder.decodeBitmap(ImageDecoder.createSource(ByteBuffer.wrap(data)),
                    (decoder, info, source) -> {
                        throw new SizeOnly(info.getSize().getWidth(), info.getSize().getHeight());
                    });
        } catch (SizeOnly size) {
            return new int[] {size.width, size.height};
        } catch (Exception e) {
            // Not a picture Android reads.
        }
        return null;
    }

    // The picture as RGBA bytes, 8 bits a channel, rows packed, at width x
    // height (0 for its own size); the size comes back in sizeOut. Null if
    // unreadable.
    public static byte[] decode(byte[] data, int width, int height, int[] sizeOut) {
        try {
            Bitmap bitmap = ImageDecoder.decodeBitmap(
                    ImageDecoder.createSource(ByteBuffer.wrap(data)),
                    (decoder, info, source) -> {
                        // Pixels the CPU can read, in sRGB (an HDR photo
                        // would otherwise come as 16-bit floats).
                        decoder.setAllocator(ImageDecoder.ALLOCATOR_SOFTWARE);
                        decoder.setTargetColorSpace(ColorSpace.get(ColorSpace.Named.SRGB));
                        if (width > 0 && height > 0) decoder.setTargetSize(width, height);
                    });
            if (bitmap.getConfig() != Bitmap.Config.ARGB_8888) {
                final Bitmap converted = bitmap.copy(Bitmap.Config.ARGB_8888, false);
                bitmap.recycle();
                bitmap = converted;
            }
            // ARGB_8888 lies in memory as R, G, B, A.
            final ByteBuffer pixels = ByteBuffer.allocate(bitmap.getByteCount());
            bitmap.copyPixelsToBuffer(pixels);
            sizeOut[0] = bitmap.getWidth();
            sizeOut[1] = bitmap.getHeight();
            bitmap.recycle();
            return pixels.array();
        } catch (Exception | OutOfMemoryError e) {
            return null;
        }
    }
}
