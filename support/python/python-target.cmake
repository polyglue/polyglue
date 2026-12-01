# The CPython extension support is header-only. The consumer finds Python with Development.Module before attaching it.
if(NOT TARGET Python3::Module)
    find_package(Python3 3.13 REQUIRED COMPONENTS Interpreter Development.Module)
endif()

add_library(polyglue-python INTERFACE)
add_library(PolyGlue::python ALIAS polyglue-python)
target_include_directories(polyglue-python INTERFACE "${CMAKE_CURRENT_LIST_DIR}/include")
target_link_libraries(polyglue-python INTERFACE PolyGlue::cpp Python3::Module)
target_compile_features(polyglue-python INTERFACE cxx_std_20)
