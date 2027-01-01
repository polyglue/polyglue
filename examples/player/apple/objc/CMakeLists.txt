cmake_minimum_required(VERSION 3.25)
project(PolyGluePlayerObjc LANGUAGES C CXX OBJC OBJCXX)

enable_testing()
add_subdirectory(../../native player-native)

add_library(player-objc-bindings STATIC)
target_compile_options(player-objc-bindings PRIVATE -fobjc-arc -Wall -Wextra -Werror)
polyglue_add_module(player-objc-bindings ../../generated LANGUAGES objc)
set_target_properties(player-objc-bindings PROPERTIES OBJCXX_STANDARD 20 OBJCXX_STANDARD_REQUIRED ON OBJCXX_EXTENSIONS OFF)

add_executable(player-objc player-check.m objc-device-name.m objc-media-player.m)
target_compile_options(player-objc PRIVATE -fobjc-arc -Wall -Wextra -Werror -fmodules "-fmodules-cache-path=${CMAKE_CURRENT_BINARY_DIR}/clang-cache")
target_link_libraries(player-objc PRIVATE player-objc-bindings player-core "-framework AVFAudio")
add_test(NAME player-objc COMMAND player-objc)
