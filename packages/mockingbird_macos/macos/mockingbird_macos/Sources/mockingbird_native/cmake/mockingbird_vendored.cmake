# The vendored libraries compiled into the engine, and
# mockingbird_link_vendored(target), which adds them to a target with their
# warnings off. Versions are in third_party/<name>/VENDORED_FROM.txt.
set(_tp "${MOCKINGBIRD_ROOT}/third_party")

file(GLOB_RECURSE _mockingbird_fvad "${_tp}/libfvad/src/*.c")
set(_mockingbird_rnnoise "")
foreach(_name celt_lpc denoise kiss_fft pitch rnn nnet nnet_default
              parse_lpcnet_weights rnnoise_data rnnoise_tables)
  list(APPEND _mockingbird_rnnoise "${_tp}/rnnoise/src/${_name}.c")
endforeach()
set(MOCKINGBIRD_VENDORED_SOURCES
    ${_mockingbird_fvad} "${_tp}/pffft/pffft.c"
    "${_tp}/pffft/pffft_common.c" ${_mockingbird_rnnoise})

set(OPUS_BUILD_PROGRAMS OFF CACHE BOOL "" FORCE)
set(OPUS_BUILD_TESTING OFF CACHE BOOL "" FORCE)
set(OPUS_INSTALL_PKG_CONFIG_MODULE OFF CACHE BOOL "" FORCE)
set(OPUS_INSTALL_CMAKE_CONFIG_MODULE OFF CACHE BOOL "" FORCE)
set(OPUS_BUILD_SHARED_LIBRARY OFF CACHE BOOL "" FORCE)
set(OPUS_ENABLE_FLOAT_API ON CACHE BOOL "" FORCE)
set(OPUS_FIXED_POINT OFF CACHE BOOL "" FORCE)
add_subdirectory("${_tp}/opus" "${CMAKE_CURRENT_BINARY_DIR}/_opus" EXCLUDE_FROM_ALL)

function(mockingbird_link_vendored target)
  set(_tp "${MOCKINGBIRD_ROOT}/third_party")
  target_sources(${target} PRIVATE ${MOCKINGBIRD_VENDORED_SOURCES})
  target_include_directories(${target} SYSTEM PRIVATE
      "${_tp}/miniaudio" "${_tp}/libfvad/include" "${_tp}/libfvad/src"
      "${_tp}/pffft" "${_tp}/rnnoise/include" "${_tp}/rnnoise/src")
  target_compile_definitions(${target} PRIVATE
      MOCKINGBIRD_HAVE_OPUS=1 MOCKINGBIRD_HAVE_RNNOISE=1 PFFFT_STATIC_DEFINE)
  target_link_libraries(${target} PRIVATE opus)
  set(_quiet "-w")
  if(MSVC)
    set(_quiet "/w")
  endif()
  set_source_files_properties(${MOCKINGBIRD_VENDORED_SOURCES}
      "${MOCKINGBIRD_ROOT}/src/capture/miniaudio_impl.c"
      TARGET_DIRECTORY ${target} PROPERTIES COMPILE_FLAGS "${_quiet}")
endfunction()
