cmake_minimum_required(VERSION 3.25)
project(PolyGlueAccountsCSharp LANGUAGES C CXX)

include(../../generated/support/cmake/polyglue.cmake)

# The app binary the generated C# loads with P/Invoke: the C++ implementation and the C# bridge of both modules, so they share one runtime.
add_library(samples SHARED ../cpp/accounts.cpp)
polyglue_add_module(samples ../domain/generated LANGUAGES cpp csharp)
polyglue_add_module(samples ../repository/generated LANGUAGES cpp csharp)
set_target_properties(samples PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)

if(MSVC)
    target_compile_options(samples PRIVATE /W4 /WX)
else()
    target_compile_options(samples PRIVATE -Wall -Wextra -Werror)
endif()
