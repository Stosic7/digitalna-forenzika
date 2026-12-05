cmake_minimum_required(VERSION 3.16)
project(veo VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

option(VEO_SANITIZE "ASan i UBSan" OFF)
option(VEO_WERROR "upozorenja kao greske" OFF)

add_compile_options(-Wall -Wextra -Wpedantic)
if(VEO_WERROR)
  add_compile_options(-Werror)
endif()
if(VEO_SANITIZE)
  add_compile_options(-fsanitize=address,undefined -fno-sanitize-recover=undefined -fno-omit-frame-pointer)
  add_link_options(-fsanitize=address,undefined)
endif()

add_library(veo_core STATIC
  src/common/ByteUtils.cpp
  src/bmp/BmpImage.cpp
  src/crypto/Crc32.cpp
  src/crypto/Sha256.cpp
  src/crypto/KeyDerivation.cpp
  src/crypto/RandomGenerator.cpp
  src/stego/Payload.cpp
  src/stego/PositionSequence.cpp
  src/stego/Embedder.cpp
  src/analysis/ChiSquare.cpp
  src/analysis/RsAnalysis.cpp
  src/analysis/BitPlane.cpp
  src/analysis/Histogram.cpp
  src/analysis/Metrics.cpp
)
target_include_directories(veo_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)

add_executable(veo
  src/cli/main.cpp
  src/cli/Arguments.cpp
  src/cli/Commands.cpp
)
target_link_libraries(veo PRIVATE veo_core)

add_executable(veo_experiment experiments/Experiment.cpp)
target_link_libraries(veo_experiment PRIVATE veo_core)

enable_testing()
add_executable(veo_tests
  tests/TestMain.cpp
  tests/TestHelpers.cpp
  tests/TestBmp.cpp
  tests/TestCrypto.cpp
  tests/TestStego.cpp
  tests/TestAnalysis.cpp
)
target_link_libraries(veo_tests PRIVATE veo_core)
add_test(NAME unit COMMAND veo_tests)
