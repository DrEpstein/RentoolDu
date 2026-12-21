#!/bin/sh
set -e

if ! command -v gcc >/dev/null 2>&1; then
    echo "N/a gcc."
    exit 1
fi

gcc -O2 -Wall -Wextra rentooldu.c -lncurses -o rentooldu
echo "Builded ./rentooldu"
exec ./rentooldu
