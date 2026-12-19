# RNNoise: its sources, the int8 weights (the float copy is five times the size
# and several times slower), and on x86 the SSE4.1 and AVX2 kernels, one of
# which is chosen when the engine starts.
include(CheckCSourceCompiles)

set(_rnnoise "${MOCKINGBIRD_ROOT}/third_party/rnnoise/src")
set(MOCKINGBIRD_RNNOISE_SOURCES "")
foreach(_name celt_lpc denoise kiss_fft pitch rnn nnet nnet_default
              parse_lpcnet_weights rnnoise_data rnnoise_tables)
  list(APPEND MOCKINGBIRD_RNNOISE_SOURCES "${_rnnoise}/${_name}.c")
endforeach()
set(MOCKINGBIRD_RNNOISE_DEFINITIONS DISABLE_DEBUG_FLOAT)
set(MOCKINGBIRD_RNNOISE_SSE4_1_FLAGS "")
set(MOCKINGBIRD_RNNOISE_AVX2_FLAGS "")

check_c_source_compiles("
#if !(defined(__x86_64__) || defined(__i386__) || defined(_M_X64) || defined(_M_IX86))
#error not x86
#endif
int main(void) { return 0; }" MOCKINGBIRD_TARGET_IS_X86)

if(MOCKINGBIRD_TARGET_IS_X86 AND NOT EMSCRIPTEN)
  foreach(_name x86cpu x86_dnn_map nnet_sse4_1 nnet_avx2)
    list(APPEND MOCKINGBIRD_RNNOISE_SOURCES "${_rnnoise}/x86/${_name}.c")
  endforeach()
  list(APPEND MOCKINGBIRD_RNNOISE_DEFINITIONS RNN_ENABLE_X86_RTCD)
  if(MSVC)
    list(APPEND MOCKINGBIRD_RNNOISE_DEFINITIONS __SSE2__)
    set(MOCKINGBIRD_RNNOISE_SSE4_1_FLAGS "/D__SSSE3__ /D__SSE4_1__")
    set(MOCKINGBIRD_RNNOISE_AVX2_FLAGS "/arch:AVX2 /D__FMA__ /D__SSE4_1__")
  else()
    list(APPEND MOCKINGBIRD_RNNOISE_DEFINITIONS CPU_INFO_BY_ASM)
    set(MOCKINGBIRD_RNNOISE_SSE4_1_FLAGS "-msse4.1")
    set(MOCKINGBIRD_RNNOISE_AVX2_FLAGS "-mavx -mfma -mavx2")
  endif()
endif()

# Warnings off, as for every vendored source, plus what each file needs.
function(mockingbird_rnnoise_properties target quiet)
  set(_dir "${MOCKINGBIRD_ROOT}/third_party/rnnoise/src/x86")
  set_source_files_properties(${MOCKINGBIRD_RNNOISE_SOURCES}
      TARGET_DIRECTORY ${target} PROPERTIES
      COMPILE_FLAGS "${quiet}"
      COMPILE_DEFINITIONS "${MOCKINGBIRD_RNNOISE_DEFINITIONS}")
  set_source_files_properties("${_dir}/nnet_sse4_1.c" TARGET_DIRECTORY ${target}
      PROPERTIES COMPILE_FLAGS "${quiet} ${MOCKINGBIRD_RNNOISE_SSE4_1_FLAGS}")
  set_source_files_properties("${_dir}/nnet_avx2.c" TARGET_DIRECTORY ${target}
      PROPERTIES COMPILE_FLAGS "${quiet} ${MOCKINGBIRD_RNNOISE_AVX2_FLAGS}")
endfunction()
