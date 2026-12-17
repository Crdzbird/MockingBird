# The doctest suite: every test_*.cpp here, linked against the static engine.
file(GLOB _tests CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp")
add_executable(test_mockingbird ${_tests})
target_link_libraries(test_mockingbird PRIVATE mockingbird_static)
target_include_directories(test_mockingbird PRIVATE "${MOCKINGBIRD_ROOT}/src")
target_include_directories(test_mockingbird SYSTEM PRIVATE "${MOCKINGBIRD_ROOT}/third_party/doctest")
target_compile_options(test_mockingbird PRIVATE ${MOCKINGBIRD_WARN_FLAGS})
target_compile_definitions(test_mockingbird PRIVATE
    MOCKINGBIRD_HAVE_OPUS=1 MOCKINGBIRD_HAVE_RNNOISE=1
    MOCKINGBIRD_TEST_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/fixtures")
if(MOCKINGBIRD_HAVE_NEURAL_VAD)
  target_compile_definitions(test_mockingbird PRIVATE
      MOCKINGBIRD_HAVE_NEURAL_VAD=1 MOCKINGBIRD_HAVE_SOUND_CLASS=1)
endif()
if(WIN32 AND MOCKINGBIRD_HAVE_NEURAL_VAD AND NOT MOCKINGBIRD_ORT_STATIC)
  add_custom_command(TARGET test_mockingbird POST_BUILD
      COMMAND ${CMAKE_COMMAND} -E copy_if_different
              ${ONNXRUNTIME_ROOT}/lib/onnxruntime.dll $<TARGET_FILE_DIR:test_mockingbird>)
endif()
set_target_properties(test_mockingbird PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")
add_test(NAME mockingbird_unit COMMAND test_mockingbird)
