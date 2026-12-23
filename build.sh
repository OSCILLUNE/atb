#!/bin/sh
set -eu
cd "$(dirname "$0")"
zig cc -target aarch64-linux-gnu.2.33 -O2 -Wall -Wextra -Werror selector.c menu.c hw.c -o sampleboot/sampleselect
llvm-strip --strip-unneeded sampleboot/sampleselect
