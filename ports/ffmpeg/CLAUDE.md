# ports/ffmpeg/

Loaded when working under `ports/ffmpeg/`. The root `CLAUDE.md` keeps a one-line summary.

- **Own FFmpeg:** vcpkg's `ffmpeg` overlaid by `ports/ffmpeg/` (with `--enable-asm` for arm64 Android, and a `mbedtls` feature vcpkg's port lacks: `--enable-mbedtls`; bump the copy with vcpkg's port and carry both over), shared, with dav1d, vpx, xml2, zlib, and its TLS through **mbedTLS** (2026-11-10, the user's request: BoringSSL was asked for first, but FFmpeg 9's configure needs OpenSSL's `DTLS_get_data_mtu`, which BoringSSL lacks; mbedTLS is FFmpeg's own supported backend and the one curl already uses, built in statically: `libavformat.so` went from 8.0 to 3.7 MB, no OpenSSL left in vcpkg). Its five `lib*.so` go in `QT_ANDROID_EXTRA_LIBS` and overwrite Qt Multimedia's (same names and ABI, `LIBAVCODEC_63`), so Qt's FFmpeg plugin loads them unchanged.
- **OpenSSL:** KDAB's prebuilt `libssl_3.so`/`libcrypto_3.so` (`ANDROID_OPENSSL_ROOT`, commit `b71f147`), now only for Qt's own TLS backend (`qopensslbackend`); FFmpeg's https no longer uses them (checked 2026-11-10: an https MP4 played on the phone through mbedTLS).
