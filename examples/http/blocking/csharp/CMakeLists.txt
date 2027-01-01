cmake_minimum_required(VERSION 3.25)
project(PolyGlueHttpBlockingCSharp LANGUAGES C CXX)

include(../../../generated/support/cmake/polyglue.cmake)

# The app binary the generated C# loads with P/Invoke: the blocking C++ client and the C# bridge.
add_library(samples SHARED ../cpp/blocking-http-client.cpp)
polyglue_add_module(samples ../generated LANGUAGES cpp csharp)
set_target_properties(samples PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_compile_options(samples PRIVATE -Wall -Wextra -Werror)
