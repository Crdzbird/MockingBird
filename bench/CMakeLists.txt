# The engine's own benchmarks, through the public C ABI:
# bench_mockingbird [seconds] is the CPU cost per second of audio for each
# feature combination, bench_latency [seconds] how long packets are held back
# on live capture, which it stands in for with a backend of its own.
foreach(_bench mockingbird:throughput.cpp latency:latency.cpp)
  string(REPLACE ":" ";" _bench "${_bench}")
  list(GET _bench 0 _name)
  list(GET _bench 1 _source)
  add_executable(bench_${_name} ${_source})
  target_link_libraries(bench_${_name} PRIVATE mockingbird_static)
  target_include_directories(bench_${_name} PRIVATE "${MOCKINGBIRD_ROOT}/src")
  target_compile_options(bench_${_name} PRIVATE ${MOCKINGBIRD_WARN_FLAGS})
  target_compile_definitions(bench_${_name} PRIVATE
      MOCKINGBIRD_BENCH_FIXTURE_DIR="${MOCKINGBIRD_ROOT}/tests/fixtures")
  set_target_properties(bench_${_name} PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")
endforeach()
