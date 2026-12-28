#!/bin/sh
# Cross-compile the same production source with mocks for the system libraries.
# Run from the project root on Linux. Requires Python 3 and the unicorn module.
set -eu
mkdir -p build/arm-tests
for arch in arm64 arm64e; do
    flags="-target $arch-apple-ios15.0 -std=c11 -Os -fvisibility=hidden -Wall -Wextra -Werror -fPIC"
    clang $flags -c NoMultitaskingDots.c -o "build/arm-tests/$arch.o"
    clang $flags -I. -c tests/arm/harness.c -o "build/arm-tests/harness-$arch.o"
    ld64.lld -arch "$arch" -platform_version ios 15.0 15.2 -dylib -no_adhoc_codesign \
        -o "build/arm-tests/$arch.dylib" "build/arm-tests/$arch.o" "build/arm-tests/harness-$arch.o"
done
cd build/arm-tests
python3 ../../tests/arm/test.py
