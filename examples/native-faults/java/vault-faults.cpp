#include <jni.h>

#include <memory>
#include <polyglue/jni/global.hpp>
#include <polyglue/service-registry.hpp>

#include "cpp-vault.hpp"
#include "jni-fault-injector.hpp"

using vault::sample::JniFaultInjector;

// The Java sweep sets the C++ vault in its service slot and replaces the JNI functions it fails, before its first call.
extern "C" JNIEXPORT jboolean JNICALL Java_polyglue_example_VaultFaults_nativeInstall(JNIEnv* env, jclass) {
    polyglue::ServiceRegistry::set<vault::Vault>(std::make_shared<vault::sample::CppVault>("main"));
    return JniFaultInjector::install(env) ? JNI_TRUE : JNI_FALSE;
}

extern "C" JNIEXPORT void JNICALL Java_polyglue_example_VaultFaults_nativeArm(JNIEnv*, jclass, jlong point) {
    JniFaultInjector::arm(static_cast<long>(point));
}

extern "C" JNIEXPORT jboolean JNICALL Java_polyglue_example_VaultFaults_nativeDisarm(JNIEnv*, jclass) {
    return JniFaultInjector::disarm() ? JNI_TRUE : JNI_FALSE;
}

extern "C" JNIEXPORT jlong JNICALL Java_polyglue_example_VaultFaults_nativeGlobalReferences(JNIEnv*, jclass) {
    return static_cast<jlong>(polyglue::jni::Global::live());
}

extern "C" JNIEXPORT jlong JNICALL Java_polyglue_example_VaultFaults_nativeVaults(JNIEnv*, jclass) {
    return static_cast<jlong>(vault::sample::CppVault::live.load());
}

extern "C" JNIEXPORT void JNICALL Java_polyglue_example_VaultFaults_nativeClear(JNIEnv*, jclass) {
    polyglue::ServiceRegistry::clear<vault::Vault>();
}

// The Java benchmark measures the generated bridge without the fault injector, so it only sets and clears the C++ vault.
extern "C" JNIEXPORT void JNICALL Java_polyglue_example_VaultBench_nativeInstall(JNIEnv*, jclass) {
    polyglue::ServiceRegistry::set<vault::Vault>(std::make_shared<vault::sample::CppVault>("main"));
}

extern "C" JNIEXPORT void JNICALL Java_polyglue_example_VaultBench_nativeClear(JNIEnv*, jclass) {
    polyglue::ServiceRegistry::clear<vault::Vault>();
}
