# Finds the ONNX Runtime behind Silero, YAMNet, keywords and speaker
# verification: ONNXRUNTIME_ROOT when set, otherwise Homebrew. Sets
# MOCKINGBIRD_HAVE_NEURAL_VAD, and MOCKINGBIRD_ORT_STATIC for a static build,
# and gives mockingbird_link_onnxruntime(target).
# Include it before mockingbird_vendored.cmake: the C runtime and exception flags
# it sets have to reach the vendored libraries too.
set(_brew /opt/homebrew /usr/local)
find_path(ONNXRUNTIME_INCLUDE_DIR onnxruntime_cxx_api.h
          HINTS ${ONNXRUNTIME_ROOT}/include
          PATHS /opt/homebrew/opt/onnxruntime /usr/local/opt/onnxruntime ${_brew}
          PATH_SUFFIXES include/onnxruntime)
find_library(ONNXRUNTIME_LIBRARY onnxruntime
             HINTS ${ONNXRUNTIME_ROOT}/lib
             PATHS /opt/homebrew/opt/onnxruntime /usr/local/opt/onnxruntime ${_brew}
             PATH_SUFFIXES lib)
if(NOT ONNXRUNTIME_INCLUDE_DIR OR NOT ONNXRUNTIME_LIBRARY)
  message(WARNING "Mockingbird: ONNX Runtime was not found, so the neural detectors are left "
                  "out; set ONNXRUNTIME_ROOT or run `brew install onnxruntime`.")
  return()
endif()
set(MOCKINGBIRD_HAVE_NEURAL_VAD ON)
message(STATUS "Mockingbird: Neural VAD enabled (ONNX Runtime at ${ONNXRUNTIME_LIBRARY})")

if(ONNXRUNTIME_LIBRARY MATCHES "\\.a$" AND NOT EMSCRIPTEN)
  set(MOCKINGBIRD_ORT_STATIC ON)
elseif(WIN32 AND NOT EXISTS "${ONNXRUNTIME_ROOT}/lib/onnxruntime.dll")
  set(MOCKINGBIRD_ORT_STATIC ON)
endif()

# The static build uses MSVC's release C runtime, so everything here does too,
# in debug builds as well; the engine shares only C types with its host. With
# policy CMP0091 off, as in Flutter's Windows runner, the flag variables pick
# the runtime instead.
if(MOCKINGBIRD_ORT_STATIC AND MSVC)
  set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreadedDLL")
  add_compile_definitions(_ITERATOR_DEBUG_LEVEL=0)
  foreach(_flags CMAKE_C_FLAGS_DEBUG CMAKE_CXX_FLAGS_DEBUG)
    string(REPLACE "/MDd" "/MD" ${_flags} "${${_flags}}")
  endforeach()
endif()

# ONNX Runtime's WebAssembly build catches exceptions through JavaScript, and
# every object in the module has to agree.
if(EMSCRIPTEN)
  add_compile_options(-sDISABLE_EXCEPTION_CATCHING=0)
  add_link_options(-sDISABLE_EXCEPTION_CATCHING=0)
endif()

# Static symbols stay hidden, so an app can load another ONNX Runtime.
function(mockingbird_link_onnxruntime target)
  target_compile_definitions(${target} PRIVATE MOCKINGBIRD_HAVE_NEURAL_VAD=1 MOCKINGBIRD_HAVE_SOUND_CLASS=1)
  target_include_directories(${target} SYSTEM PRIVATE ${ONNXRUNTIME_INCLUDE_DIR})
  target_link_libraries(${target} PRIVATE ${ONNXRUNTIME_LIBRARY})
  if(MOCKINGBIRD_ORT_STATIC AND NOT WIN32)
    target_link_libraries(${target} PRIVATE ${CMAKE_DL_LIBS})
    if(NOT APPLE)
      target_link_options(${target} PRIVATE "LINKER:--exclude-libs,ALL")
    endif()
  endif()
endfunction()
