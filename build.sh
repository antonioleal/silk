#!/bin/bash
# Build Silk into ./build and run the tests.
# Needs cmake, a C++17 compiler and wxWidgets >= 3.2.

set -e

SCRIPT_DIR="$( cd "$( dirname "${BASH_SOURCE[0]}" )" &> /dev/null && pwd )"
BUILD_DIR="$SCRIPT_DIR/build"

cmake -S "$SCRIPT_DIR" -B "$BUILD_DIR" -DCMAKE_BUILD_TYPE=Release
cmake --build "$BUILD_DIR" -j"$(nproc)"
"$BUILD_DIR/silk-tests"

echo "Built $BUILD_DIR/silk"
