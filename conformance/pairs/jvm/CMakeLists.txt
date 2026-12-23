cmake_minimum_required(VERSION 3.25)
project(polyglue_conformance_pairs LANGUAGES C CXX)

set(POLYGLUE_BUNDLES "" CACHE PATH "Directory of the generated bundles, one per target and module, such as cpp-pairs")

add_subdirectory("${POLYGLUE_BUNDLES}/kotlin-pairs/support" support)
include("${POLYGLUE_BUNDLES}/kotlin-pairs/support/jni/jni-target.cmake")

find_package(Python3 3.12 REQUIRED COMPONENTS Interpreter Development.Module Development.Embed)

set(MODULE_SOURCES)
set(MODULE_HEADERS)

foreach(module units roads rails)
    list(APPEND MODULE_SOURCES "${POLYGLUE_BUNDLES}/java-${module}/${module}-java.cpp" "${POLYGLUE_BUNDLES}/kotlin-${module}/${module}-kotlin.cpp")
    list(APPEND MODULE_HEADERS "${POLYGLUE_BUNDLES}/cpp-${module}/include")
endforeach()

# The app binary takes its default name from the module. The $<0:> expression keeps multi-config generators from adding a configuration folder.
add_library(pairs_native SHARED ../c/c-buffer-consumer.c ../c/c-buffer-partner.c ../c/c-clerk.c ../c/c-consumer.c ../c/c-flow-consumer.c ../c/c-flow-partner.c ../c/c-model-consumer.c ../c/c-model-partner.c ../c/c-object-consumer.c ../c/c-object-partner.c ../c/c-objects.c ../c/c-partner.c ../c/c-slot-consumer.c ../c/c-slot-partner.c ../c/c-stamp-consumer.c ../c/c-stamp-partner.c ../c/c-travel-consumer.c ../c/c-travel-partner.c ../cpp/roster.cpp "${POLYGLUE_BUNDLES}/cpp-pairs/pairs.cpp" "${POLYGLUE_BUNDLES}/java-pairs/pairs-java.cpp" "${POLYGLUE_BUNDLES}/kotlin-pairs/pairs-kotlin.cpp" ${MODULE_SOURCES})
target_include_directories(pairs_native PRIVATE "${POLYGLUE_BUNDLES}/cpp-pairs" ${MODULE_HEADERS} ../cpp)
target_link_libraries(pairs_native PRIVATE polyglue::cpp polyglue::jni Python3::Python)

foreach(module units roads rails pairs)
    include("${POLYGLUE_BUNDLES}/python-${module}/polyglue-integration.cmake")
    cmake_language(CALL polyglue_attach_${module} pairs_native)
endforeach()

set_target_properties(pairs_native PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib$<0:>" RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib$<0:>")

if(MSVC)
    target_compile_options(pairs_native PRIVATE /W4 /WX /utf-8)
else()
    target_compile_options(pairs_native PRIVATE -Wall -Wextra -Werror)
    # Strict C11 hides the POSIX sleep and threads that the C host uses.
    target_compile_definitions(pairs_native PRIVATE $<$<COMPILE_LANGUAGE:C>:_POSIX_C_SOURCE=200809L>)
endif()
