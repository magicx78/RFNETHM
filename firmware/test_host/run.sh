#!/bin/sh
# Baut und startet die Host-Tests (nur gcc oder clang nötig, kein ESP-IDF).
set -e
cd "$(dirname "$0")"
out=$(mktemp -d); trap 'rm -rf "$out"' EXIT
${CC:-cc} -std=gnu17 -Wall -Wextra -Werror -g -fsanitize=address,undefined \
    -Istubs -I../src test_hbrfeth.c ../src/hmu_frame.c -o "$out/test"
"$out/test"
