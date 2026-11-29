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
if ! "$sdk_bin/prospero-pkg-config" --exists sdl2; then
    printf '%s\n' 'Instale o SDL2 para PS5 no SDK indicado.' >&2
    exit 1
fi

sdl_flags="$("$sdk_bin/prospero-pkg-config" --cflags --libs sdl2)"
read -r -a sdl_arguments <<< "$sdl_flags"
mkdir -p -- "$output_dir"
"$sdk_bin/prospero-clang" -std=c11 -Wall -Wextra -Werror -O2 \
    -o "$output_dir/anit-ps5.elf" "$source_dir/main.c" "$source_dir/storage.c" "${sdl_arguments[@]}"
printf '%s\n' "$output_dir/anit-ps5.elf"
