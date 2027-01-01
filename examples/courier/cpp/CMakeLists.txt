cmake_minimum_required(VERSION 3.25)
project(PolyGlueCourier LANGUAGES C CXX)

include(../generated/support/cmake/polyglue.cmake)

# The app binary that the Dart check loads: the C++ code and the Dart bridge of the module.
add_library(courier-dart SHARED courier.cpp packer.cpp)
polyglue_add_module(courier-dart ../generated LANGUAGES cpp dart)
set_target_properties(courier-dart PROPERTIES OUTPUT_NAME courier CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
if(APPLE)
    set_target_properties(courier-dart PROPERTIES FRAMEWORK TRUE MACOSX_FRAMEWORK_IDENTIFIER dev.polyglue.courier-dart)
endif()

if(MSVC)
    target_compile_options(courier-dart PRIVATE /W4 /WX)
else()
    target_compile_options(courier-dart PRIVATE -Wall -Wextra -Werror)
endif()
