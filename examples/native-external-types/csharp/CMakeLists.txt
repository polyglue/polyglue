cmake_minimum_required(VERSION 3.25)
project(PolyGlueGeoCSharp LANGUAGES C CXX)

include(../generated/support/cmake/polyglue.cmake)

# The app binary the generated C# loads with P/Invoke: the C++ location service with its C++ GeoPoint adapter and the C# bridge.
add_library(geo SHARED ../src/location-service.cpp)
polyglue_add_module(geo ../generated LANGUAGES cpp csharp)
target_include_directories(geo PRIVATE ../include)
set_target_properties(geo PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)

if(MSVC)
    target_compile_options(geo PRIVATE /W4 /WX)
else()
    target_compile_options(geo PRIVATE -Wall -Wextra -Werror)
endif()
