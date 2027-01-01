cmake_minimum_required(VERSION 3.25)
project(PolyGlueHttpTransportCSharp LANGUAGES C CXX)

include(../../../generated/support/cmake/polyglue.cmake)

# The app binary the generated C# loads with P/Invoke: the C++ side of the transport check and the C# bridge.
add_library(samples SHARED ../cpp/transport-fixture.cpp)
polyglue_add_module(samples ../generated LANGUAGES cpp csharp)
set_target_properties(samples PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_compile_options(samples PRIVATE -Wall -Wextra -Werror)
