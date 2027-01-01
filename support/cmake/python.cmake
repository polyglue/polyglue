# The CPython extension support is header-only. The consumer finds Python with Development.Module before attaching it.
if(NOT TARGET Python3::Module)
    find_package(Python3 3.12 REQUIRED COMPONENTS Interpreter Development.Module)
endif()

add_library(polyglue-python INTERFACE)
add_library(polyglue::python ALIAS polyglue-python)
target_include_directories(polyglue-python INTERFACE "${polyglueSupportRoot}/python/include")
target_link_libraries(polyglue-python INTERFACE polyglue::cpp Python3::Module)
target_compile_features(polyglue-python INTERFACE cxx_std_20)
