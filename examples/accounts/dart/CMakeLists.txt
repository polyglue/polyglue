cmake_minimum_required(VERSION 3.25)
project(PolyGlueAccountsDart LANGUAGES C CXX)

include(../../generated/support/cmake/polyglue.cmake)

# The app binary the generated Dart opens: the C++ implementation and the Dart bridge of both modules.
add_library(accounts-dart SHARED ../cpp/accounts.cpp)
polyglue_add_module(accounts-dart ../domain/generated LANGUAGES cpp dart)
polyglue_add_module(accounts-dart ../repository/generated LANGUAGES cpp dart)
target_include_directories(accounts-dart PRIVATE ../cpp)
set_target_properties(accounts-dart PROPERTIES OUTPUT_NAME samples CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
if(APPLE)
    set_target_properties(accounts-dart PROPERTIES FRAMEWORK TRUE MACOSX_FRAMEWORK_IDENTIFIER dev.polyglue.accounts-dart)
endif()

if(MSVC)
    target_compile_options(accounts-dart PRIVATE /W4 /WX)
else()
    target_compile_options(accounts-dart PRIVATE -Wall -Wextra -Werror)
endif()
