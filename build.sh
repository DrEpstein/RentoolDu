#!/bin/sh
set -e

if ! command -v gcc >/dev/null 2>&1; then
    echo "Нет gcc."
    exit 1
fi

gcc -O2 -Wall -Wextra rentooldu.c -lncurses -o rentooldu
echo "Собрано: ./rentooldu"
exec ./rentooldu