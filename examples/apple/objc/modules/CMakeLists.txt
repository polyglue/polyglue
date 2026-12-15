cmake_minimum_required(VERSION 3.25)
project(PolyGlueObjcModules LANGUAGES C CXX OBJC OBJCXX)

enable_testing()
set(POLYGLUE_PANTRY_OBJC_BUNDLE "" CACHE PATH "Directory containing the generated Objective-C bindings of the pantry module")
set(POLYGLUE_KITCHEN_OBJC_BUNDLE "" CACHE PATH "Directory containing the generated Objective-C bindings of the kitchen module")
set(POLYGLUE_PANTRY_CPP_BUNDLE "" CACHE PATH "Directory containing the generated C++ bindings of the pantry module")
set(POLYGLUE_KITCHEN_CPP_BUNDLE "" CACHE PATH "Directory containing the generated C++ bindings of the kitchen module")
add_subdirectory("${POLYGLUE_KITCHEN_OBJC_BUNDLE}/support" support)
include("${POLYGLUE_KITCHEN_OBJC_BUNDLE}/support/objc/objc-target.cmake")

# Each module's Objective-C bindings compile on their own, and the kitchen reaches the pantry's headers through its module and its C header prefix.
file(GLOB pantry_sources CONFIGURE_DEPENDS "${POLYGLUE_PANTRY_OBJC_BUNDLE}/objc/*.mm")
add_library(pantry-objc STATIC ${pantry_sources})
target_include_directories(pantry-objc PUBLIC "${POLYGLUE_PANTRY_OBJC_BUNDLE}/objc" "${POLYGLUE_PANTRY_OBJC_BUNDLE}/include")
target_link_libraries(pantry-objc PUBLIC polyglue::objc)

file(GLOB kitchen_sources CONFIGURE_DEPENDS "${POLYGLUE_KITCHEN_OBJC_BUNDLE}/objc/*.mm")
add_library(kitchen-objc STATIC ${kitchen_sources})
target_include_directories(kitchen-objc PUBLIC "${POLYGLUE_KITCHEN_OBJC_BUNDLE}/objc")
target_link_libraries(kitchen-objc PUBLIC pantry-objc)

foreach(bindings pantry-objc kitchen-objc)
    target_compile_options(${bindings} PRIVATE -fobjc-arc -Wall -Wextra -Werror)
    set_target_properties(${bindings} PROPERTIES OBJCXX_STANDARD 20 OBJCXX_STANDARD_REQUIRED ON OBJCXX_EXTENSIONS OFF)
endforeach()

add_library(cpp-fixture STATIC cpp/kitchen.cpp "${POLYGLUE_KITCHEN_CPP_BUNDLE}/kitchen.cpp")
target_include_directories(cpp-fixture PRIVATE "${POLYGLUE_KITCHEN_CPP_BUNDLE}" "${POLYGLUE_PANTRY_CPP_BUNDLE}/include")
target_link_libraries(cpp-fixture PUBLIC polyglue::cpp)

add_executable(objc-check modules-check.m objc-scale.m objc-tare-scale.m)
target_compile_options(objc-check PRIVATE -fobjc-arc -Wall -Wextra -Werror -fmodules "-fmodules-cache-path=${CMAKE_CURRENT_BINARY_DIR}/clang-cache")
target_link_libraries(objc-check PRIVATE kitchen-objc cpp-fixture)
add_test(NAME objc-modules COMMAND objc-check)
