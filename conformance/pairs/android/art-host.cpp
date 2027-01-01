#include "art-runtime.hpp"

extern "C" JNIEXPORT void JNICALL Java_conformance_pairs_android_ArtHost_connect(JNIEnv* environment, jobject, jclass type) {
    conformance::pairs::ArtRuntime::connect(environment, type);
}
