cmake_minimum_required(VERSION 3.25)
project(PolyGlueCSharpFaults LANGUAGES C CXX)

include(../generated/support/cmake/polyglue.cmake)

# The app binary the generated C# loads with P/Invoke: the C++ vault, its C# bridge, the fault injector with its allocation operators and the controls the sweep calls.
add_library(strongbox SHARED ../vault-controls.cpp ../fault-operators.cpp)
polyglue_add_module(strongbox ../generated LANGUAGES cpp csharp)
set_target_properties(strongbox PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)

# The .NET host loads libstdc++ into the global scope before the app binary, so on Linux the binary binds its own calls to its own allocation operators, as every Windows DLL does.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_link_options(strongbox PRIVATE "-Wl,-Bsymbolic-functions")
endif()

if(MSVC)
    target_compile_options(strongbox PRIVATE /W4 /WX)
else()
    target_compile_options(strongbox PRIVATE -Wall -Wextra -Werror)
endif()
