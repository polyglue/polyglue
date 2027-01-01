#ifndef POLYGLUE_JNI_LANGUAGE_HPP
#define POLYGLUE_JNI_LANGUAGE_HPP

namespace polyglue::jni {

// The languages of the JVM. One app binary can serve both, and each one has its own class for the same C++ type. These are the classes of the support that differ.
struct Java {
    static constexpr const char* result = "polyglue/support/PolyGlueResult";
    static constexpr const char* unit = nullptr;
    static constexpr const char* future = "Ljava/util/concurrent/CompletableFuture;";
    static constexpr const char* calls = "polyglue/support/FutureCalls";
    static constexpr const char* callSignature = "(Lpolyglue/support/NativeCall;)Ljava/util/concurrent/CompletableFuture;";
    static constexpr const char* continuation = "";
    static constexpr const char* callbackContinuation = "";
    static constexpr const char* flow = "Ljava/util/concurrent/Flow$Publisher;";
    static constexpr const char* flows = "polyglue/support/Publishers";
};

struct Kotlin {
    static constexpr const char* result = "polyglue/support/kotlin/PolyGlueResult";
    static constexpr const char* unit = "kotlin/Unit";
    static constexpr const char* future = "Ljava/lang/Object;";
    static constexpr const char* calls = "polyglue/support/kotlin/SuspendCalls";
    static constexpr const char* callSignature = "(Lpolyglue/support/NativeCall;Lkotlin/coroutines/Continuation;)Ljava/lang/Object;";
    static constexpr const char* continuation = "Lkotlin/coroutines/Continuation;";
    // The function type of a lambda takes any object for each parameter, also for the continuation.
    static constexpr const char* callbackContinuation = "Ljava/lang/Object;";
    static constexpr const char* flow = "Lkotlinx/coroutines/flow/Flow;";
    static constexpr const char* flows = "polyglue/support/kotlin/Flows";
};

}  // namespace polyglue::jni

#endif
