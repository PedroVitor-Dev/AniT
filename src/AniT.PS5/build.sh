#!/usr/bin/env bash
set -euo pipefail

: "${PS5_PAYLOAD_SDK:?Defina PS5_PAYLOAD_SDK com o caminho do SDK para PS5}"
sdk_bin="${PS5_PAYLOAD_SDK}/bin"
source_dir="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
output_dir="$source_dir/build"

if [[ ! -x "$sdk_bin/prospero-clang" || ! -x "$sdk_bin/prospero-pkg-config" ]]; then
    printf '%s\n' 'Toolchain Prospero não encontrado no SDK indicado.' >&2
    exit 1
fi
packages=( SDL2_ttf 'sdl2 >= 2.0.18' libavformat libavcodec libswscale libavutil jansson )
if ! "$sdk_bin/prospero-pkg-config" --exists "${packages[@]}"; then
    printf '%s\n' 'Instale SDL2, SDL2_ttf, FFmpeg e Jansson para PS5 no SDK indicado.' >&2
    exit 1
fi

library_flags="$("$sdk_bin/prospero-pkg-config" --cflags --libs "${packages[@]}")"
read -r -a library_arguments <<< "$library_flags"
mkdir -p -- "$output_dir"
font_source="$output_dir/anit-font.c"
{
    printf '%s\n' 'const unsigned char anit_font[] = {'
    od -An -v -tu1 "$source_dir/fonts/AtkinsonHyperlegibleNext.ttf" |
        awk '{ for (i = 1; i <= NF; ++i) printf "%s,", $i; print "" }'
    printf '%s\n' '};' 'const int anit_font_size = sizeof anit_font;'
} > "$font_source"
"$sdk_bin/prospero-clang" -std=c11 -Wall -Wextra -Werror -O2 \
    -o "$output_dir/anit-ps5.elf" "$source_dir/main.c" "$source_dir/storage.c" \
    "$source_dir/player.c" "$source_dir/network.c" "$source_dir/library.c" \
    "$source_dir/ui.c" "$source_dir/progress.c" "$font_source" "${library_arguments[@]}"
printf '%s\n' "$output_dir/anit-ps5.elf"
