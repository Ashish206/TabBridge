#!/bin/zsh
set -eu
cd "$(dirname "$0")"
tests="$PWD"
tmpdir=$(mktemp -d)
trap 'rm -rf "$tmpdir"' EXIT
cd "$tmpdir"
for file in rate_contract sample_test; do
    clang -fobjc-arc -Wall -Wextra -Werror -mmacosx-version-min=14.0 -O2 -framework Foundation -framework VideoToolbox -framework CoreVideo -framework CoreMedia "$tests/$file.m" -o "$file"
done
./rate_contract
ffmpeg -v error -f lavfi -i color=c=red:s=2800x1752:r=120:d=0.016 -c:v libx264 -threads 4 -preset veryfast -profile:v high -bf 0 -x264-params scenecut=0 -frames:v 2 -f h264 -y two.h264
./sample_test
ffmpeg -loglevel error -i two.h264 -f rawvideo -pix_fmt yuv420p ref.yuv
ffmpeg -loglevel error -i roundtrip.h264 -f rawvideo -pix_fmt yuv420p actual.yuv
cmp ref.yuv actual.yuv
echo "The reconstructed two-frame H.264 reference decodes identically."
for dim in 2800x1752 2560x1600 2640x1650; do
    ffmpeg -v error -f lavfi -i color=c=red:s=${dim}:r=120:d=0.10 -c:v libx264 -threads 4 -preset veryfast -profile:v high -bf 0 -x264-params scenecut=0 -t 0.10 -y "$dim.mp4"
    ffprobe -v error -select_streams v -show_entries stream=codec_name,width,height,level,r_frame_rate -of default=nw=1 "$dim.mp4"
done
