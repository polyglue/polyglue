cmake_minimum_required(VERSION 3.25)
project(PolyGluePlayerObjc LANGUAGES C CXX OBJC OBJCXX)

enable_testing()
add_subdirectory(../../native player-native)
include("${POLYGLUE_OBJC_BUNDLE}/support/objc/objc-target.cmake")

file(GLOB generated_sources CONFIGURE_DEPENDS "${POLYGLUE_OBJC_BUNDLE}/objc/*.mm")
add_library(player-objc-bindings STATIC ${generated_sources})
target_include_directories(player-objc-bindings PUBLIC "${POLYGLUE_OBJC_BUNDLE}/objc")
target_compile_options(player-objc-bindings PRIVATE -fobjc-arc -Wall -Wextra -Werror)
target_link_libraries(player-objc-bindings PUBLIC polyglue::objc)
set_target_properties(player-objc-bindings PROPERTIES OBJCXX_STANDARD 20 OBJCXX_STANDARD_REQUIRED ON OBJCXX_EXTENSIONS OFF)

add_executable(player-objc player-check.m ObjcDeviceName.m ObjcMediaPlayer.m)
target_compile_options(player-objc PRIVATE -fobjc-arc -Wall -Wextra -Werror -fmodules "-fmodules-cache-path=${CMAKE_CURRENT_BINARY_DIR}/clang-cache")
target_link_libraries(player-objc PRIVATE player-objc-bindings player-core "-framework AVFAudio")
# The bindings are a static library, and -ObjC links every Objective-C object in it, so the declaration of a class the IDL names loads even when nothing in the app refers to its interface.
target_link_options(player-objc PRIVATE -ObjC)
add_test(NAME player-objc COMMAND player-objc)
