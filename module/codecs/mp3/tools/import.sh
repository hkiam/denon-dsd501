#!/bin/sh
# Takes the MPEG audio decoder's files over from FFmpeg's source (import.sh FFMPEG-SOURCE; ours are 9.1's): as they are
# there, but for the #include lines, which ../av.h replaces (the build includes it ahead of every file), and one table.
set -eu
cd "$(dirname "$0")/../ffmpeg"
mkdir -p arm
for f in mpegaudiodec_fixed.c mpegaudiodec_template.c mpegaudiodec_common.c mpegaudiodec_common_tablegen.h \
  mpegaudio_tablegen.h mpegaudiodecheader.c mpegaudiodecheader.h mpegaudiotabs.h mpegaudiodata.c mpegaudiodata.h mpegaudiotabs.c mpegaudio.c \
  mpegaudiodsp_data.c mpegaudiodsp_fixed.c mpegaudiodsp_template.c mpegaudiodsp.h dct32_fixed.c dct32_template.c \
  dct32.h mpegaudio.h get_bits.h vlc.c vlc.h mathops.h arm/mathops.h; do
  sed -E '/^# *include "(libavutil\/|libavcodec\/|config|avcodec\.h|codec_|decode\.h|defs\.h|version_major|mpeg4audio)/d' \
    "$1/libavcodec/$f" >"$f"
done
# the channel layouts of MPEG-4: not of MP3
sed -i.old '/ff_mpa_cicp_channel_layout_masks/,/^};/d' mpegaudiotabs.h && rm mpegaudiotabs.h.old
cp "$1/COPYING.LGPLv2.1" .
