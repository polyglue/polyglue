# The support defines JNI_OnLoad for the app binary. An app binary with its own JNI_OnLoad turns this off and returns polyglue_jni_on_load(vm) from it.
option(POLYGLUE_JNI_ON_LOAD "Define JNI_OnLoad in the PolyGlue JNI support" ON)

add_library(polyglue-jni OBJECT "${CMAKE_CURRENT_LIST_DIR}/load.cpp" "${CMAKE_CURRENT_LIST_DIR}/creators.cpp" "${CMAKE_CURRENT_LIST_DIR}/owner.cpp" "${CMAKE_CURRENT_LIST_DIR}/async-consumer.cpp" "${CMAKE_CURRENT_LIST_DIR}/services.cpp" "${CMAKE_CURRENT_LIST_DIR}/cancellation.cpp" "${CMAKE_CURRENT_LIST_DIR}/data.cpp" "${CMAKE_CURRENT_LIST_DIR}/stream.cpp" "${CMAKE_CURRENT_LIST_DIR}/weak.cpp")
add_library(polyglue::jni ALIAS polyglue-jni)
target_include_directories(polyglue-jni PUBLIC "${CMAKE_CURRENT_LIST_DIR}/include")
target_compile_features(polyglue-jni PUBLIC cxx_std_20)
target_link_libraries(polyglue-jni PUBLIC polyglue::cpp)
set_target_properties(polyglue-jni PROPERTIES CXX_EXTENSIONS OFF POSITION_INDEPENDENT_CODE ON)

if(POLYGLUE_JNI_ON_LOAD)
    target_compile_definitions(polyglue-jni PRIVATE POLYGLUE_JNI_ON_LOAD)
endif()

# A JDK on Windows loads its own copy of the C++ runtime first, and many JDKs bring one older than 14.40, where the constant std::mutex of a newer compiler crashes. Every source of the app binary builds the mutex the older runtime knows.
if(MSVC)
    target_compile_definitions(polyglue-runtime PRIVATE _DISABLE_CONSTEXPR_MUTEX_CONSTRUCTOR)
    target_compile_definitions(polyglue-jni PUBLIC _DISABLE_CONSTEXPR_MUTEX_CONSTRUCTOR)
endif()

if(NOT ANDROID)
    find_package(JNI REQUIRED OPTIONAL_COMPONENTS JVM)
    target_include_directories(polyglue-jni SYSTEM PUBLIC ${JNI_INCLUDE_DIRS})
endif()
