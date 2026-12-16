# The WebAssembly module and its JavaScript glue, with the entry points in
# scripts/wasm_exports.txt. scripts/build_wasm.sh builds it twice, with and
# without SIMD.
add_executable(mockingbird_wasm)
mockingbird_configure_target(mockingbird_wasm)
set_target_properties(mockingbird_wasm PROPERTIES OUTPUT_NAME mockingbird SUFFIX ".js")
file(READ "${MOCKINGBIRD_ROOT}/scripts/wasm_exports.txt" _mockingbird_exports)
string(STRIP "${_mockingbird_exports}" _mockingbird_exports)
target_link_options(mockingbird_wasm PRIVATE
    -sMODULARIZE=1 -sEXPORT_ES6=1 -sEXPORT_NAME=createMockingbirdModule
    -sENVIRONMENT=web,worker,node -sALLOW_MEMORY_GROWTH=1
    -sEXPORTED_FUNCTIONS=${_mockingbird_exports}
    -sEXPORTED_RUNTIME_METHODS=HEAPU8,HEAP8,HEAP16,HEAPU16,HEAP32,HEAPU32,HEAPF32,HEAPF64,UTF8ToString
    -sINITIAL_MEMORY=32MB -sSTACK_SIZE=1MB)
