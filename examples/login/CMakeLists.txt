cmake_minimum_required(VERSION 3.25)
project(PolyGlueHttpLogin LANGUAGES C CXX)

find_package(CURL 7.84 REQUIRED)
include(generated/support/cmake/polyglue.cmake)

add_library(login-dart SHARED login-provider.cpp http-login-worker.cpp)
polyglue_add_module(login-dart generated LANGUAGES cpp dart)
target_compile_options(login-dart PRIVATE -Wall -Wextra -Werror)
target_link_libraries(login-dart PRIVATE CURL::libcurl)
set_target_properties(login-dart PROPERTIES OUTPUT_NAME auth CXX_EXTENSIONS OFF)
if(APPLE)
    set_target_properties(login-dart PROPERTIES FRAMEWORK TRUE MACOSX_FRAMEWORK_IDENTIFIER dev.polyglue.login-dart)
endif()
