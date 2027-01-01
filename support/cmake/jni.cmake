# The support defines JNI_OnLoad for the app binary. An app binary with its own JNI_OnLoad turns this off and returns polyglue_jni_on_load(vm) from it.
option(POLYGLUE_JNI_ON_LOAD "Define JNI_OnLoad in the PolyGlue JNI support" ON)

add_library(polyglue-jni OBJECT "${polyglueSupportRoot}/jni/adapted.cpp" "${polyglueSupportRoot}/jni/async.cpp" "${polyglueSupportRoot}/jni/binding.cpp" "${polyglueSupportRoot}/jni/collections.cpp" "${polyglueSupportRoot}/jni/convert.cpp" "${polyglueSupportRoot}/jni/data.cpp" "${polyglueSupportRoot}/jni/environment.cpp" "${polyglueSupportRoot}/jni/errors.cpp" "${polyglueSupportRoot}/jni/global.cpp" "${polyglueSupportRoot}/jni/load.cpp" "${polyglueSupportRoot}/jni/machine.cpp" "${polyglueSupportRoot}/jni/native.cpp" "${polyglueSupportRoot}/jni/parcel.cpp" "${polyglueSupportRoot}/jni/signal.cpp" "${polyglueSupportRoot}/jni/stream.cpp" "${polyglueSupportRoot}/jni/text.cpp" "${polyglueSupportRoot}/jni/thread.cpp" "${polyglueSupportRoot}/jni/weak.cpp")
add_library(polyglue::jni ALIAS polyglue-jni)
target_include_directories(polyglue-jni PUBLIC "${polyglueSupportRoot}/jni/include")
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
