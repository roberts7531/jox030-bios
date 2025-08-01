#!/bin/bash

set -e

ELF="$1"
OUT="$2"

if [[ -z "$ELF" || -z "$OUT" ]]; then
    echo "Usage: $0 <input.elf> <output.bin>"
    exit 1
fi

SECTIONS=(.startup .text .data)

echo "Creating binary from: $ELF"
#rm -f "$OUT"

for sec in "${SECTIONS[@]}"; do
    # Extract the line for the section
    line=$(m68k-elf-readelf -W -S "$ELF" | grep -E "^\s*\[[0-9]+\]" | grep -w "$sec")
    if [[ -z "$line" ]]; then
        echo "Section $sec not found!"
        exit 1
    fi

    # Extract Off (column 6) and Size (column 7)
    hex_offset=$(echo "$line" | awk '{ print $(NF-6) }')
    hex_size=$(echo "$line" | awk '{ print $(NF-5) }')

    offset=$((0x$hex_offset))
    size=$((0x$hex_size))

    echo "Adding $sec (offset=$offset, size=$size)"
    dd if="$ELF" of="$OUT" bs=1 skip=$offset count=$size conv=notrunc oflag=append status=none
done

echo "Done. Output: $OUT"
