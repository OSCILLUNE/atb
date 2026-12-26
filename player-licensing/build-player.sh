#!/bin/sh
# Offline recipient rebuild from supplied corresponding sources. No downloads.
set -eu
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
repo=$(CDPATH= cd -- "$here/.." && pwd)
app="$repo/player-source/emupler-studio-047-source"
work=$(mktemp -d "${TMPDIR:-/tmp}/atb-player-rebuild.XXXXXX")
LLVM_BIN=${LLVM_BIN:-/opt/homebrew/opt/llvm/bin}
CAIRO_PREFIX=${CAIRO_PREFIX:-/opt/homebrew/opt/cairo}
export PATH="$LLVM_BIN:$PATH"
tar -xzf "$here/source-inputs/emupler-studio-ffmpeg-7.1-source.tar.gz" -C "$work"
JOBS=4 sh "$work/emupler-studio-ffmpeg-source/build-five.sh" "$work/libs"
ff="$work/libs/ffmpeg-7.1"
mkdir "$work/link";cd "$work/link"
cc -O2 -I"$CAIRO_PREFIX/include/cairo" "$app/about_art.c" -L"$CAIRO_PREFIX/lib" -lcairo -o about-art-host
./about-art-host
zig cc -target aarch64-linux-gnu.2.34 -O2 -fPIC -fno-sanitize=all -Wno-date-time -std=gnu11 -Wall -ffile-prefix-map="$app"=player-source -ffile-prefix-map="$work"=player-build -I"$app/native" -I"$ff" "$app/studio-source/emupler_studio.c" "$app/studio-source/studio_wav.c" "$app/native/audio_pcm.c" "$ff/libavformat/libavformat.a" "$ff/libavcodec/libavcodec.a" "$ff/libswscale/libswscale.a" "$ff/libswresample/libswresample.a" "$ff/libavutil/libavutil.a" -Wl,--gc-sections "$app/native/hw.c" -lm -ldl -lpthread -o atb-player
llvm-strip --strip-unneeded -o atb-player.stripped atb-player
shasum -a 256 atb-player.stripped
printf '%s\n' "$work/link/atb-player.stripped"
