#!/bin/bash
# gradi projekat i pokrece testove
set -e

cmake -S . -B build/dev -DCMAKE_BUILD_TYPE=Debug -DVEO_WERROR=ON
cmake --build build/dev -j 8
./build/dev/veo_tests

# ista provera uz ASan i UBSan
cmake -S . -B build/asan -DCMAKE_BUILD_TYPE=Debug -DVEO_SANITIZE=ON
cmake --build build/asan -j 8
./build/asan/veo_tests

cmake -S . -B build/release -DCMAKE_BUILD_TYPE=Release
cmake --build build/release -j 8
