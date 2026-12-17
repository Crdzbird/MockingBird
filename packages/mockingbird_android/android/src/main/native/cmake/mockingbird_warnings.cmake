# Strict warnings on Clang and GCC, the default level on MSVC. The C++-only
# ones stay off the C translation units.
if(MSVC)
  set(MOCKINGBIRD_WARN_FLAGS /W3)
else()
  set(_mockingbird_warn_cxx -Wnon-virtual-dtor -Wold-style-cast -Woverloaded-virtual)
  set(MOCKINGBIRD_WARN_FLAGS
      -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wsign-conversion
      -Wcast-align -Wunused -Wnull-dereference -Wdouble-promotion -Wformat=2
      -Wimplicit-fallthrough
      "$<$<COMPILE_LANGUAGE:CXX>:${_mockingbird_warn_cxx}>")
endif()
