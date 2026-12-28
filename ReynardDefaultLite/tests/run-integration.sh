#!/bin/sh
# Run from the source directory with Linux clang and GNU libobjc4 available.
set -eu
mkdir -p build
${HOSTCLANG:-clang} -std=c11 -Wall -Wextra -Werror -O2 \
  -fobjc-runtime=gcc -fexceptions -fobjc-exceptions \
  Redirect.c Platform.m tests/integration.m ${HOST_OBJC:--lobjc} -o build/integration
for entry in normal no-app incomplete-proxy no-bundle-url wrong-id proxy-throws off-main-start; do
    ./build/integration "$entry"
done
