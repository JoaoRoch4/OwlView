# FFmpeg headers

The public headers of FFmpeg 9.0.2 (libavcodec 63.1.102, libavformat,
libavutil, libswscale, libswresample), copied unchanged from Termux's `ffmpeg`
package (`$PREFIX/include`) on 2026-10-18, so the phone and the cloud build
compile `src/reduce/` against the same ones. The libraries they declare are
not here: the app links the ones Qt Multimedia already puts in the APK
(`<Qt for Android>/lib/libav*.so`, libavcodec 63.1.101, the same ABI).

LGPL-2.1-or-later (`LICENSES/LGPL-2.1-or-later.txt`), as FFmpeg's own build
for Qt. Update them together with Qt: a new libavcodec major breaks the ABI.
