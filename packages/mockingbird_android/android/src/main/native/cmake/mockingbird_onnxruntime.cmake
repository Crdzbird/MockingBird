# The reduced, static ONNX Runtime the platform packages link, as the ONNX
# Runtime builds workflow publishes it: downloaded once per build tree,
# checked against its SHA-256, and unpacked to <build>/<name>. Setting the
# environment variable MOCKINGBIRD_ORT_DIR to a directory holding unpacked
# archives, as scripts/build_ort_static.sh leaves them, skips the download.
set(MOCKINGBIRD_ORT_RELEASE "onnxruntime-1.32.0-mockingbird.1")

function(mockingbird_onnxruntime target out_root)
  set(_name "onnxruntime-mockingbird-1.32.0-${target}")
  if(EXISTS "$ENV{MOCKINGBIRD_ORT_DIR}/${_name}/include/onnxruntime_cxx_api.h")
    set(${out_root} "$ENV{MOCKINGBIRD_ORT_DIR}/${_name}" PARENT_SCOPE)
    return()
  endif()
  set(_sha_android-arm64-v8a   "31d184c500e4f988e0467fdb4fe9a838ed59f540ef31871cb7c128a377e9b361")
  set(_sha_android-armeabi-v7a "5f61fd209c55d390e0c5bcc48bbd0535d23ad2bb2036a10efd147a0582462b14")
  set(_sha_android-x86_64      "23b0e47dccc428104503f8be199136de117b85dbaed1f8d55cf4caba21b13175")
  set(_sha_android-x86         "5a8a05161083b4238b6e7a456971bb06e910005a3080c48818bc51d84c304fb4")
  set(_sha_linux-x64           "056ab926451c3f7bba8ec7a3e594855e5690b0646d8aa2ff264b307b38ab74f3")
  set(_sha_linux-aarch64       "87a15c627c7654af1b1330193773da96e66accb67de546b398c59e90ea9f8ca7")
  set(_sha_windows-x64         "96d0e03bd88d036d2c0fcbb5ece82019ec3078fcb6ca0b0384a5f2ed1b2465d4")
  set(_sha_windows-arm64       "d0e28c341a05be7905189a3ea053ac3eb53f045f4bf6731dd78d5a359bad3a23")
  if(NOT DEFINED _sha_${target})
    message(FATAL_ERROR "Mockingbird: no ONNX Runtime build for ${target}")
  endif()
  set(_ext "tgz")
  if(target MATCHES "^windows")
    set(_ext "zip")
  endif()
  set(_root "${CMAKE_BINARY_DIR}/${_name}")
  if(NOT EXISTS "${_root}/include/onnxruntime_cxx_api.h")
    set(_archive "${CMAKE_BINARY_DIR}/${_name}.${_ext}")
    file(DOWNLOAD
      "https://github.com/Crdzbird/MockingBird/releases/download/${MOCKINGBIRD_ORT_RELEASE}/${_name}.${_ext}"
      "${_archive}"
      EXPECTED_HASH SHA256=${_sha_${target}}
      TLS_VERIFY ON)
    file(ARCHIVE_EXTRACT INPUT "${_archive}" DESTINATION "${CMAKE_BINARY_DIR}")
    file(REMOVE "${_archive}")
  endif()
  set(${out_root} "${_root}" PARENT_SCOPE)
endfunction()
