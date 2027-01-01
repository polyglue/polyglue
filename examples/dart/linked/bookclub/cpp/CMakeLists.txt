cmake_minimum_required(VERSION 3.25)
project(PolyGlueLinkedDart LANGUAGES C CXX)

include(../../generated/support/cmake/polyglue.cmake)

# One app binary holds the C++ code and the Dart bridge of every module, so the Dart check reaches the shelf types through the book club module and the stamps module on its own.
add_library(linked-dart SHARED desk.cpp)
polyglue_add_module(linked-dart ../../shelf/generated LANGUAGES cpp dart)
polyglue_add_module(linked-dart ../generated LANGUAGES cpp dart)
polyglue_add_module(linked-dart ../../stamps/generated LANGUAGES cpp dart)
set_target_properties(linked-dart PROPERTIES OUTPUT_NAME linked CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
if(APPLE)
    set_target_properties(linked-dart PROPERTIES FRAMEWORK TRUE MACOSX_FRAMEWORK_IDENTIFIER dev.polyglue.linked-dart)
endif()

if(MSVC)
    target_compile_options(linked-dart PRIVATE /W4 /WX)
else()
    target_compile_options(linked-dart PRIVATE -Wall -Wextra -Werror)
endif()
