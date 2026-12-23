# Attaches the version-matched PolyGlue support to one consumer target. Generated integration files call it, so a consumer never lists support files.
include_guard(GLOBAL)

set(polyglueSupportRoot "${CMAKE_CURRENT_LIST_DIR}/..")
cmake_path(NORMAL_PATH polyglueSupportRoot)

# One build uses one support tree. A second tree with another identity is a conflicting attachment, never a silent replacement.
get_property(polyglueKnownRoot GLOBAL PROPERTY POLYGLUE_SUPPORT_ROOT)

if(polyglueKnownRoot AND NOT polyglueKnownRoot STREQUAL polyglueSupportRoot)
    file(READ "${polyglueKnownRoot}/CMakeLists.txt" polyglueKnownIdentity)
    file(READ "${polyglueSupportRoot}/CMakeLists.txt" polyglueNewIdentity)

    if(NOT polyglueKnownIdentity STREQUAL polyglueNewIdentity)
        message(FATAL_ERROR "PolyGlue support at ${polyglueSupportRoot} conflicts with the support already attached from ${polyglueKnownRoot}")
    endif()
endif()

if(NOT polyglueKnownRoot)
    set_property(GLOBAL PROPERTY POLYGLUE_SUPPORT_ROOT "${polyglueSupportRoot}")
endif()

# The bundle of each language brings only its own component, so an app with several languages finds each one in the tree that has it.
set_property(GLOBAL APPEND PROPERTY POLYGLUE_COMPONENT_ROOTS "${polyglueSupportRoot}")

function(polyglue_attach_support target)
    cmake_parse_arguments(PARSE_ARGV 1 polyglue "" "" "COMPONENTS")

    if(NOT TARGET ${target})
        message(FATAL_ERROR "polyglue_attach_support: ${target} is not a target")
    endif()

    get_target_property(mode ${target} POLYGLUE_CORE_MODE)

    if(NOT mode)
        set(mode embedded)
    endif()

    # Embedded links the static core into the final image, so separate images keep isolated cores. Shared links the one shared core the consumer builds with POLYGLUE_SHARED. Borrowed links forwarders to the table of the core that owns the process, and an owner image of the same build links polyglue::owner.
    if(NOT mode MATCHES "^(embedded|shared|borrowed)$")
        message(FATAL_ERROR "polyglue_attach_support: POLYGLUE_CORE_MODE ${mode} is not available. Use embedded, shared or borrowed")
    endif()

    get_property(root GLOBAL PROPERTY POLYGLUE_SUPPORT_ROOT)
    get_property(componentRoots GLOBAL PROPERTY POLYGLUE_COMPONENT_ROOTS)

    if(NOT TARGET polyglue-runtime)
        if(mode STREQUAL "shared")
            set(POLYGLUE_SHARED ON)
        elseif(mode STREQUAL "borrowed")
            set(POLYGLUE_BORROWED ON)
        endif()

        add_subdirectory("${root}" "${CMAKE_BINARY_DIR}/polyglue-support")
    endif()

    get_target_property(coreMode polyglue-runtime POLYGLUE_CORE_MODE)

    if(NOT mode STREQUAL coreMode)
        message(FATAL_ERROR "polyglue_attach_support: ${target} asks for the ${mode} core, but this build already has the ${coreMode} core")
    endif()

    get_target_property(attached ${target} POLYGLUE_ATTACHED_COMPONENTS)

    if(NOT attached)
        set(attached "")
    endif()

    foreach(component IN LISTS polyglue_COMPONENTS)
        if(component IN_LIST attached)
            continue()
        endif()

        if(component STREQUAL "c")
            target_link_libraries(${target} PRIVATE polyglue::runtime)
        elseif(component STREQUAL "cpp")
            target_link_libraries(${target} PRIVATE polyglue::cpp)
        elseif(component MATCHES "^(jni|objc|dart|wasm|csharp|python)$")
            if(NOT TARGET polyglue-${component})
                set(componentFile "")

                foreach(componentRoot IN LISTS componentRoots)
                    if(EXISTS "${componentRoot}/${component}/${component}-target.cmake")
                        set(componentFile "${componentRoot}/${component}/${component}-target.cmake")
                        break()
                    endif()
                endforeach()

                if(NOT componentFile)
                    message(FATAL_ERROR "polyglue_attach_support: the ${component} component is not part of any included support tree")
                endif()

                include("${componentFile}")
            endif()

            target_link_libraries(${target} PRIVATE polyglue::${component})
        else()
            message(FATAL_ERROR "polyglue_attach_support: unknown component ${component}")
        endif()

        list(APPEND attached ${component})
    endforeach()

    set_target_properties(${target} PROPERTIES POLYGLUE_ATTACHED_COMPONENTS "${attached}" POLYGLUE_CORE_MODE "${mode}")
endfunction()

# Every module of an app compiles into one app binary, and the source that opens it is added once. A module generated for another app binary is a conflict.
function(polyglue_attach_binary target binary source)
    get_target_property(known ${target} POLYGLUE_BINARY)

    if(known AND NOT known STREQUAL binary)
        message(FATAL_ERROR "polyglue_attach_binary: ${target} is the app binary ${known}, and a module was generated for the app binary ${binary}")
    endif()

    if(NOT known)
        target_sources(${target} PRIVATE "${source}")
        set_target_properties(${target} PROPERTIES POLYGLUE_BINARY "${binary}")
    endif()
endfunction()
