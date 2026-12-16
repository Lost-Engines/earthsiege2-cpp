#!/usr/bin/env bash
# Private shared libraries for the binary archives. Source builds use pkg-config as usual.
set -euo pipefail
prefix=${1:?supply an absolute installation directory}
archive=ffmpeg-8.1.2.tar.xz
digest=464beb5e7bf0c311e68b45ae2f04e9cc2af88851abb4082231742a74d97b524c
mkdir -p "$prefix/source"
cd "$prefix/source"
if [[ ! -f "$archive" ]]; then
    curl --fail --location --retry 3 "https://ffmpeg.org/releases/$archive" -o "$archive"
fi
if command -v sha256sum >/dev/null; then
    echo "$digest  $archive" | sha256sum -c -
else
    echo "$digest  $archive" | shasum -a 256 -c -
fi
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
tar -xf "$archive" -C "$work" --strip-components=1
cd "$work"
extra=()
case $(uname -s) in
    Darwin) extra+=(--cc=clang --install-name-dir=@rpath --disable-asm --extra-cflags=-ffp-contract=off) ;;
    MINGW*|MSYS*) extra+=(--target-os=mingw32 --arch=x86_64 --cc=gcc --extra-ldflags=-static-libgcc) ;;
esac
./configure --prefix="$prefix" --disable-autodetect --disable-static --enable-shared \
    --disable-debug --disable-programs --disable-doc --disable-network --disable-x86asm \
    --disable-avdevice --disable-avfilter --disable-everything --enable-protocol=file \
    --enable-demuxer=avi,flac,wav,ogg,mp3 --enable-parser=flac,vorbis,mpegaudio \
    --enable-decoder=aasc,cinepak,indeo3,indeo4,msrle,msvideo1,pcm_u8,pcm_s16le,flac,vorbis,mp3float \
    "${extra[@]}"
make -j
make install
cp COPYING.LGPLv2.1 "$prefix/source/"
# Native UCRT64 pkgconf needs the Windows spelling of an MSYS installation path.
if [[ $(uname -s) == MINGW* ]]; then
    sed -i "s|$prefix|$(cygpath -m "$prefix")|g" "$prefix"/lib/pkgconfig/*.pc
fi
