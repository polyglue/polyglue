#ifndef POLYGLUE_JNI_LOAD_H
#define POLYGLUE_JNI_LOAD_H

#include <jni.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Connects the support to the JVM that loads the app binary and returns the JNI version it needs, or JNI_ERR. The support defines JNI_OnLoad with it. An app binary with its own JNI_OnLoad builds with POLYGLUE_JNI_ON_LOAD off and returns this result from it. */
JNIEXPORT jint JNICALL polyglue_jni_on_load(JavaVM* vm);

#ifdef __cplusplus
}
#endif

#endif
