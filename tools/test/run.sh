#!/bin/bash
# Tests of the parts that need no watch: the flip detector and the rules of the game.
set -e
cd "$(dirname "$0")/../.."
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
F="-std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=all -Isrc/c"
gcc $F tools/test/test_flip.c src/c/flip.c -lm -o "$T/flip" && "$T/flip"
if [ -f src/c/rules.c ]; then gcc $F tools/test/test_rules.c src/c/rules.c -lm -o "$T/rules" && "$T/rules" "$@"; fi
