cmake_minimum_required(VERSION 3.25)
project(PolyGlueMailboxDart LANGUAGES C CXX)

include(../generated/support/cmake/polyglue.cmake)

# The app binary that the Dart check loads: the C++ code and the Dart bridge of the module.
add_library(mailbox-dart SHARED ../cpp/mailbox.cpp)
polyglue_add_module(mailbox-dart ../generated LANGUAGES cpp dart)
set_target_properties(mailbox-dart PROPERTIES OUTPUT_NAME mailbox CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
if(APPLE)
    set_target_properties(mailbox-dart PROPERTIES FRAMEWORK TRUE MACOSX_FRAMEWORK_IDENTIFIER dev.polyglue.mailbox-dart)
endif()

if(MSVC)
    target_compile_options(mailbox-dart PRIVATE /W4 /WX)
else()
    target_compile_options(mailbox-dart PRIVATE -Wall -Wextra -Werror)
endif()
