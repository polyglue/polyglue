cmake_minimum_required(VERSION 3.25)
project(PolyGlueHttpClient LANGUAGES C CXX)

enable_testing()
set(POLYGLUE_GENERATED_DIR "" CACHE PATH "Directory containing the generated C++ bindings of the http module")
add_subdirectory("${POLYGLUE_GENERATED_DIR}/support" support)
find_package(Python3 REQUIRED COMPONENTS Interpreter)
find_package(Threads REQUIRED)

# The C consumer and the C++ provider link into one program. They meet only through the generated C ABI.
add_executable(http-check c/http-check.c cpp/http-client.cpp cpp/socket-loop-state.cpp "${POLYGLUE_GENERATED_DIR}/polyglue-native.cpp")
set_target_properties(http-check PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_include_directories(http-check PRIVATE "${POLYGLUE_GENERATED_DIR}" cpp)
target_compile_options(http-check PRIVATE -Wall -Wextra -Werror)
target_link_libraries(http-check PRIVATE polyglue::cpp Threads::Threads)
add_test(NAME http-check COMMAND Python3::Interpreter "${CMAKE_CURRENT_SOURCE_DIR}/run-check.py" "$<TARGET_FILE:http-check>")

# The live smoke reaches a public service. It never runs in the routine tests, which only use the local fixture server.
add_executable(http-live c/http-live.c cpp/http-client.cpp cpp/socket-loop-state.cpp "${POLYGLUE_GENERATED_DIR}/polyglue-native.cpp")
set_target_properties(http-live PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_include_directories(http-live PRIVATE "${POLYGLUE_GENERATED_DIR}" cpp)
target_compile_options(http-live PRIVATE -Wall -Wextra -Werror)
target_link_libraries(http-live PRIVATE polyglue::cpp Threads::Threads)

# The same C++ client as a library, so the managed checks link it next to their generated bindings.
add_library(http-core STATIC cpp/http-client.cpp cpp/socket-loop-state.cpp "${POLYGLUE_GENERATED_DIR}/polyglue-native.cpp")
set_target_properties(http-core PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF POSITION_INDEPENDENT_CODE ON)
target_include_directories(http-core PRIVATE "${POLYGLUE_GENERATED_DIR}" cpp)
target_compile_options(http-core PRIVATE -Wall -Wextra -Werror)
target_link_libraries(http-core PUBLIC polyglue::cpp Threads::Threads)
