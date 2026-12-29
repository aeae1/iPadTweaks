#!/bin/sh
# Compile the real initialization and decision code with model runtime services.
set -eu
mkdir -p build/arm
for arch in arm64 arm64e; do
    clang -target "$arch"-apple-ios15.2 -std=c11 -Os -Wall -Wextra -Werror -fPIC \
        -I. -DNS_ARM -fno-jump-tables -fno-stack-protector -c tests/simulation.c -o build/arm/"$arch".o
    ld64.lld -arch "$arch" -platform_version ios 15.2 15.2 -dylib -no_adhoc_codesign \
        -o build/arm/"$arch".dylib build/arm/"$arch".o
done
python3 tests/arm.py
