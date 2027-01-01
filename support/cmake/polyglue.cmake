# Generic functions for an app that builds with CMake. Include this file from the support folder and call them from your own CMakeLists.txt. They know the layout of the support folder and of a generated module, never the name of a module.
#
#   include(modules/support/cmake/polyglue.cmake)
#
#   add_library(shop SHARED ${SHOP_SOURCES})
#   polyglue_add_module(shop modules/cart/generated LANGUAGES cpp kotlin)
#
# Languages: c, cpp, csharp, dart, java, js, kotlin, objc, python and swift. The Swift code compiles in the package of the app and calls the C API of the module, which swift and c add.
include_guard(GLOBAL)

cmake_path(GET CMAKE_CURRENT_LIST_DIR PARENT_PATH polyglueSupportRoot)
set_property(GLOBAL PROPERTY POLYGLUE_SUPPORT_ROOT "${polyglueSupportRoot}")

# Adds the support the given languages need to a target. The build compiles each part once, however many targets and modules use it.
function(polyglue_add_support target)
    cmake_parse_arguments(PARSE_ARGV 1 polyglue "" "" "LANGUAGES")

    if(NOT TARGET ${target})
        message(FATAL_ERROR "polyglue_add_support: ${target} is not a target")
    endif()

    if(NOT polyglue_LANGUAGES OR polyglue_UNPARSED_ARGUMENTS)
        message(FATAL_ERROR "polyglue_add_support: name the languages after LANGUAGES, such as LANGUAGES cpp kotlin")
    endif()

    get_property(polyglueSupportRoot GLOBAL PROPERTY POLYGLUE_SUPPORT_ROOT)
    get_target_property(mode ${target} POLYGLUE_CORE_MODE)

    if(NOT mode)
        set(mode embedded)
    endif()

    # Embedded links the static core into the final image, so separate images keep isolated cores. Shared links the one shared core the build makes. Borrowed links forwarders to the table of the core that owns the process, and an owner image of the same build links polyglue::owner.
    if(NOT mode MATCHES "^(embedded|shared|borrowed)$")
        message(FATAL_ERROR "polyglue_add_support: POLYGLUE_CORE_MODE ${mode} is not available. Use embedded, shared or borrowed")
    endif()

    if(NOT TARGET polyglue-runtime)
        include("${polyglueSupportRoot}/cmake/core.cmake")
    endif()

    get_target_property(coreMode polyglue-runtime POLYGLUE_CORE_MODE)

    if(NOT mode STREQUAL coreMode)
        message(FATAL_ERROR "polyglue_add_support: ${target} asks for the ${mode} core, but this build already has the ${coreMode} core")
    endif()

    foreach(language IN LISTS polyglue_LANGUAGES)
        if(language MATCHES "^(c|swift)$")
            target_link_libraries(${target} PUBLIC polyglue::runtime)
            continue()
        elseif(language STREQUAL "cpp")
            target_link_libraries(${target} PUBLIC polyglue::cpp)
            continue()
        elseif(language MATCHES "^(java|kotlin)$")
            set(components jni)
        elseif(language STREQUAL "csharp")
            set(components wire)
        elseif(language STREQUAL "js")
            set(components wire wasm)
        elseif(language STREQUAL "dart" AND EMSCRIPTEN)
            # Dart Web reaches the module through the JavaScript of the support.
            set(components wire wasm)
        elseif(language STREQUAL "dart")
            set(components wire dart)
        elseif(language MATCHES "^(objc|python)$")
            set(components ${language})
        else()
            message(FATAL_ERROR "polyglue_add_support: unknown language ${language}")
        endif()

        foreach(component IN LISTS components)
            if(NOT EXISTS "${polyglueSupportRoot}/cmake/${component}.cmake")
                message(FATAL_ERROR "polyglue_add_support: the support folder has no ${language}. Declare targets.${language} in a module YAML and run polyglue support again")
            endif()

            if(NOT TARGET polyglue-${component})
                include("${polyglueSupportRoot}/cmake/${component}.cmake")
            endif()

            target_link_libraries(${target} PUBLIC polyglue::${component})
        endforeach()

        # The init function of the Python extension module belongs to the app binary, which has it once.
        if(language STREQUAL "python")
            get_target_property(named ${target} POLYGLUE_PYTHON_INIT)

            if(NOT named)
                target_sources(${target} PRIVATE "${polyglueSupportRoot}/python/polyglue-binary.cpp")
                set_target_properties(${target} PROPERTIES POLYGLUE_PYTHON_INIT ON)
            endif()
        endif()
    endforeach()
endfunction()

# Adds the generated code of one module to a target: the sources of the given languages, the header folders of the module and the support they need. The folder is the one that holds c, cpp and the other languages.
function(polyglue_add_module target folder)
    cmake_parse_arguments(PARSE_ARGV 2 polyglue "" "" "LANGUAGES")
    cmake_path(ABSOLUTE_PATH folder BASE_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}" NORMALIZE)

    if(NOT IS_DIRECTORY "${folder}/cpp")
        message(FATAL_ERROR "polyglue_add_module: ${folder} is not the generated folder of a module. Run polyglue generate")
    endif()

    polyglue_add_support(${target} LANGUAGES ${polyglue_LANGUAGES})
    target_include_directories(${target} PUBLIC "${folder}/cpp" PRIVATE "${folder}")
    set(bridges "")

    # The bridge is C++20 that every language shares, and a module without interfaces has only its headers.
    target_link_libraries(${target} PUBLIC polyglue::cpp)
    file(GLOB_RECURSE moduleSources CONFIGURE_DEPENDS "${folder}/bridge/common/*.cpp")

    if(polyglue_LANGUAGES MATCHES "(^|;)(c|swift)(;|$)")
        if(NOT IS_DIRECTORY "${folder}/c")
            message(FATAL_ERROR "polyglue_add_module: ${folder} has no C API. Declare targets.c or targets.swift in its module YAML and run polyglue generate")
        endif()

        # A module with only enums has C headers and no C source.
        target_include_directories(${target} PUBLIC "${folder}/c")
        file(GLOB_RECURSE nativeSources CONFIGURE_DEPENDS "${folder}/c/internal/*.cpp")
        list(APPEND moduleSources ${nativeSources})
    endif()

    # Dart, C# and JavaScript share one bridge.
    if(polyglue_LANGUAGES MATCHES "(^|;)(csharp|dart|js)(;|$)")
        list(APPEND bridges "bridge/wire")
    endif()

    if(moduleSources)
        target_sources(${target} PRIVATE ${moduleSources})
    endif()

    foreach(language IN LISTS polyglue_LANGUAGES)
        if(language MATCHES "^(java|kotlin)$")
            list(APPEND bridges "bridge/jni/${language}")
        elseif(language STREQUAL "objc")
            if(NOT IS_DIRECTORY "${folder}/objc")
                message(FATAL_ERROR "polyglue_add_module: ${folder} has no objc code. Declare the target in its module YAML and run polyglue generate")
            endif()

            target_include_directories(${target} PUBLIC "${folder}/objc")
            file(GLOB_RECURSE objcSources CONFIGURE_DEPENDS "${folder}/objc/*.mm")

            # A module with only enums has only headers.
            if(objcSources)
                target_sources(${target} PRIVATE ${objcSources})
                set_source_files_properties(${objcSources} TARGET_DIRECTORY ${target} PROPERTIES COMPILE_OPTIONS -fobjc-arc)
                # The linker drops the classes of a static library that no code names without this option.
                target_link_options(${target} INTERFACE -ObjC)
            endif()
        elseif(NOT language MATCHES "^(c|cpp|csharp|dart|js|swift)$")
            list(APPEND bridges "${language}/internal")
        endif()
    endforeach()

    # The first call of a language would fail without its C++ code, so a missing one stops the configuration.
    foreach(bridge IN LISTS bridges)
        if(NOT IS_DIRECTORY "${folder}/${bridge}")
            message(FATAL_ERROR "polyglue_add_module: ${folder} has no ${bridge} code. Declare the target in its module YAML and run polyglue generate")
        endif()

        file(GLOB_RECURSE bridgeSources CONFIGURE_DEPENDS "${folder}/${bridge}/*.cpp")

        # A module that only declares values has only headers.
        if(bridgeSources)
            target_sources(${target} PRIVATE ${bridgeSources})
        endif()
    endforeach()
endfunction()
