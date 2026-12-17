# mockingbird_configure_target(target): what every build of the engine itself
# needs, whether shared, static or WebAssembly.
function(mockingbird_configure_target target)
  target_sources(${target} PRIVATE ${MOCKINGBIRD_SOURCES} ${MOCKINGBIRD_HEADERS})
  target_compile_definitions(${target} PRIVATE MOCKINGBIRD_BUILDING)
  target_include_directories(${target} PRIVATE "${MOCKINGBIRD_ROOT}/src"
                             PUBLIC "$<BUILD_INTERFACE:${MOCKINGBIRD_ROOT}/include>"
                                    "$<INSTALL_INTERFACE:include>")
  target_compile_options(${target} PRIVATE ${MOCKINGBIRD_WARN_FLAGS})
  mockingbird_link_vendored(${target})
  if(MOCKINGBIRD_HAVE_NEURAL_VAD)
    mockingbird_link_onnxruntime(${target})
  endif()
  if(MOCKINGBIRD_ENABLE_LOG)
    target_compile_definitions(${target} PRIVATE MOCKINGBIRD_ENABLE_LOG=1)
  endif()
  if(EMSCRIPTEN)
    return()
  endif()

  find_package(Threads REQUIRED)
  target_link_libraries(${target} PRIVATE Threads::Threads)
  if(APPLE)
    target_link_libraries(${target} PRIVATE
        "-framework CoreFoundation" "-framework CoreAudio" "-framework AudioToolbox")
    if(CMAKE_SYSTEM_NAME STREQUAL "iOS")
      target_link_libraries(${target} PRIVATE "-framework AVFoundation")
    endif()
  elseif(ANDROID)
    target_link_libraries(${target} PRIVATE log OpenSLES)
  elseif(UNIX)
    target_link_libraries(${target} PRIVATE dl m)
    if(MOCKINGBIRD_RELOCATABLE)
      set_target_properties(${target} PROPERTIES
          BUILD_WITH_INSTALL_RPATH ON INSTALL_RPATH "$ORIGIN")
    endif()
  endif()
endfunction()
