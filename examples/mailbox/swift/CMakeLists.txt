cmake_minimum_required(VERSION 3.25)
project(PolyGlueMailboxSwift LANGUAGES C CXX)

include(../generated/support/cmake/polyglue.cmake)

# The C++ code that the Swift check links.
add_library(mailbox-core STATIC ../cpp/mailbox.cpp)
set_target_properties(mailbox-core PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF POSITION_INDEPENDENT_CODE ON)
polyglue_add_module(mailbox-core ../generated LANGUAGES cpp swift)
target_compile_options(mailbox-core PRIVATE -Wall -Wextra -Werror)
