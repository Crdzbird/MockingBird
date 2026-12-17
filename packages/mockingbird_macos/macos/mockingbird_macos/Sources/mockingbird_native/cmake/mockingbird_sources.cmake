# The engine's sources, for every CMake build: the root project, the Android
# plugin and the Linux and Windows plugins. The tree is globbed, as the
# podspecs and Swift packages do, so a new file needs no build edit; a file
# for one platform only guards itself (__APPLE__, __EMSCRIPTEN__,
# MOCKINGBIRD_HAVE_OBOE).
get_filename_component(MOCKINGBIRD_ROOT "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)

file(GLOB_RECURSE MOCKINGBIRD_SOURCES CONFIGURE_DEPENDS
     "${MOCKINGBIRD_ROOT}/src/*.cpp" "${MOCKINGBIRD_ROOT}/src/*.c")
file(GLOB_RECURSE MOCKINGBIRD_HEADERS CONFIGURE_DEPENDS
     "${MOCKINGBIRD_ROOT}/src/*.hpp" "${MOCKINGBIRD_ROOT}/include/*.h")

if(APPLE)
  file(GLOB_RECURSE _mockingbird_objcxx CONFIGURE_DEPENDS "${MOCKINGBIRD_ROOT}/src/*.mm")
  list(APPEND MOCKINGBIRD_SOURCES ${_mockingbird_objcxx})
endif()

# A browser has no device backends: the page captures and plays.
if(EMSCRIPTEN)
  list(FILTER MOCKINGBIRD_SOURCES EXCLUDE REGEX "/miniaudio_[a-z_]+\\.(c|cpp)$")
endif()
