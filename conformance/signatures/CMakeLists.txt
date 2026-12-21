cmake_minimum_required(VERSION 3.25)
project(PolyGlueSignatures LANGUAGES C CXX)

enable_testing()
set(POLYGLUE_GENERATED_DIR "" CACHE PATH "Directory containing the generated C++ bindings of the atlas module")
add_subdirectory("${POLYGLUE_GENERATED_DIR}/support" support)

# The C++ survey provider and its generated glue, which every check of a call order links.
add_library(atlas-core STATIC cpp/survey.cpp "${POLYGLUE_GENERATED_DIR}/atlas.cpp")
set_target_properties(atlas-core PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF POSITION_INDEPENDENT_CODE ON)
target_include_directories(atlas-core PUBLIC "${POLYGLUE_GENERATED_DIR}" cpp)
target_compile_options(atlas-core PRIVATE -Wall -Wextra -Werror)
target_link_libraries(atlas-core PUBLIC polyglue::cpp)

add_executable(signatures-check-c c/signatures-check.c)
set_target_properties(signatures-check-c PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON LINKER_LANGUAGE CXX)
target_compile_options(signatures-check-c PRIVATE -Wall -Wextra -Werror)
target_link_libraries(signatures-check-c PRIVATE atlas-core)
add_test(NAME signatures-check-c COMMAND signatures-check-c)
