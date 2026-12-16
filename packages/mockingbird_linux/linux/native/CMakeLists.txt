cmake_minimum_required(VERSION 3.24)

# The version is the one in the public header.
file(STRINGS "${CMAKE_CURRENT_LIST_DIR}/include/mockingbird/mockingbird.h" _mockingbird_version
     REGEX "^#define MOCKINGBIRD_VERSION_(MAJOR|MINOR|PATCH) ")
string(REGEX REPLACE "[^0-9;]" "" _mockingbird_version "${_mockingbird_version}")
list(JOIN _mockingbird_version "." _mockingbird_version)

project(mockingbird
        VERSION ${_mockingbird_version}
        DESCRIPTION "Audio capture + VAD + anomaly detection with a C ABI"
        LANGUAGES C CXX)

# Clang 17 or GCC 13 and later, or MSVC 2022 on Windows.
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Symbols are hidden by default; the public C ABI opts in with MOCKINGBIRD_API.
set(CMAKE_C_VISIBILITY_PRESET hidden)
set(CMAKE_CXX_VISIBILITY_PRESET hidden)
set(CMAKE_VISIBILITY_INLINES_HIDDEN ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

option(MOCKINGBIRD_BUILD_SHARED "Build the shared library (libmockingbird.so/.dylib)" ON)
option(MOCKINGBIRD_BUILD_STATIC "Build the static library (libmockingbird.a)" ON)
option(MOCKINGBIRD_VERSIONED_SONAME "Give the shared library a versioned file name" ON)
option(MOCKINGBIRD_RELOCATABLE "Find dependencies next to the shared library on Linux" OFF)
option(MOCKINGBIRD_WASM_SIMD "Build WebAssembly with SIMD (SSE and AVX intrinsics translated)" OFF)
option(MOCKINGBIRD_ENABLE_NEURAL_VAD "Compile in the neural detectors via ONNX Runtime" OFF)
option(MOCKINGBIRD_ENABLE_EXAMPLES "Build examples/ targets" ON)
option(MOCKINGBIRD_ENABLE_TESTS "Build tests/ and bench/ targets" OFF)
option(MOCKINGBIRD_ENABLE_LOG "Trace init, model and backend status to stderr or logcat" OFF)
set(ONNXRUNTIME_ROOT "" CACHE PATH "An extracted ONNX Runtime release to build against")

# No absolute path of the build machine ends up in a binary; MSVC gets the
# same for the PDB path through /PDBALTPATH below.
if(MSVC)
  add_compile_options(/utf-8 /Zc:__cplusplus)
  add_compile_definitions(_CRT_SECURE_NO_WARNINGS)
else()
  add_compile_options("-ffile-prefix-map=${CMAKE_CURRENT_SOURCE_DIR}/=")
endif()

if(APPLE AND NOT CMAKE_OSX_DEPLOYMENT_TARGET)
  set(_mockingbird_min_os "11.0")
  if(CMAKE_SYSTEM_NAME STREQUAL "iOS")
    set(_mockingbird_min_os "13.0")
  endif()
  set(CMAKE_OSX_DEPLOYMENT_TARGET "${_mockingbird_min_os}" CACHE STRING "" FORCE)
endif()

if(EMSCRIPTEN AND MOCKINGBIRD_WASM_SIMD)
  add_compile_options(-msimd128 -msse4.1 -mavx -mfpu=neon)
endif()

include(cmake/mockingbird_sources.cmake)
include(cmake/mockingbird_warnings.cmake)
include(cmake/mockingbird_vendored.cmake)
if(MOCKINGBIRD_ENABLE_NEURAL_VAD)
  include(cmake/mockingbird_find_onnxruntime.cmake)
endif()
include(cmake/mockingbird_target.cmake)

if(EMSCRIPTEN)
  include(cmake/mockingbird_wasm.cmake)
  return()
endif()

if(MOCKINGBIRD_BUILD_SHARED)
  add_library(mockingbird SHARED)
  mockingbird_configure_target(mockingbird)
  target_compile_definitions(mockingbird PRIVATE MOCKINGBIRD_BUILD_SHARED)
  if(MOCKINGBIRD_VERSIONED_SONAME)
    set_target_properties(mockingbird PROPERTIES
        VERSION ${PROJECT_VERSION} SOVERSION ${PROJECT_VERSION_MAJOR})
  endif()
  if(MSVC)
    target_link_options(mockingbird PRIVATE "/PDBALTPATH:%_PDB%")
  endif()
endif()

if(MOCKINGBIRD_BUILD_STATIC)
  add_library(mockingbird_static STATIC)
  mockingbird_configure_target(mockingbird_static)
  if(NOT MSVC)
    set_target_properties(mockingbird_static PROPERTIES OUTPUT_NAME mockingbird)
  endif()
endif()

if(MOCKINGBIRD_ENABLE_EXAMPLES AND TARGET mockingbird)
  add_executable(smoke examples/smoke.cpp)
  target_link_libraries(smoke PRIVATE mockingbird)
  target_compile_options(smoke PRIVATE ${MOCKINGBIRD_WARN_FLAGS})
endif()

if(MOCKINGBIRD_ENABLE_TESTS AND TARGET mockingbird_static)
  enable_testing()
  add_subdirectory(tests)
  add_subdirectory(bench)
endif()
