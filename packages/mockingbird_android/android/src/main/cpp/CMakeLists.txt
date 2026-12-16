# libmockingbird.so for the Android plugin, built by Gradle's
# externalNativeBuild. The engine, its source list and its build rules are a
# copy of the repository root's, kept in ../native by scripts/sync_native.sh;
# edit them there, not here.
cmake_minimum_required(VERSION 3.22.1)
project(mockingbird LANGUAGES C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_C_VISIBILITY_PRESET hidden)
set(CMAKE_CXX_VISIBILITY_PRESET hidden)
set(CMAKE_VISIBILITY_INLINES_HIDDEN ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

set(_rules "${CMAKE_CURRENT_SOURCE_DIR}/../native/cmake")
include(${_rules}/mockingbird_sources.cmake)
include(${_rules}/mockingbird_warnings.cmake)

# The reduced static ONNX Runtime, linked in with its symbols kept private, so
# the app carries no libonnxruntime.so.
include(${_rules}/mockingbird_onnxruntime.cmake)
mockingbird_onnxruntime(android-${ANDROID_ABI} _ort_root)
set(ONNXRUNTIME_INCLUDE_DIR "${_ort_root}/include")
set(ONNXRUNTIME_LIBRARY "${_ort_root}/lib/libonnxruntime.a")
include(${_rules}/mockingbird_find_onnxruntime.cmake)
include(${_rules}/mockingbird_vendored.cmake)
include(${_rules}/mockingbird_target.cmake)

add_library(mockingbird SHARED)
mockingbird_configure_target(mockingbird)
target_compile_definitions(mockingbird PRIVATE MOCKINGBIRD_BUILD_SHARED)

# Oboe comes from its AAR through Prefab.
find_package(oboe REQUIRED CONFIG)
target_compile_definitions(mockingbird PRIVATE MOCKINGBIRD_HAVE_OBOE=1)
target_link_libraries(mockingbird PRIVATE oboe::oboe android)

# 16 KB pages, which Android 15 requires: max-page-size is what the loader
# expects, common-page-size is what lld lays segments out with.
target_link_options(mockingbird PRIVATE
    "-Wl,-z,max-page-size=16384" "-Wl,-z,common-page-size=16384")
