#include <polyglue/cancellation.h>

#include <memory>
#include <new>
#include <polyglue/jni-async-consumer.hpp>
#include <polyglue/jni-cancellation-link.hpp>
#include <polyglue/jni-errors.hpp>
#include <polyglue/jni-global-references.hpp>
#include <polyglue/jni-thread.hpp>

namespace polyglue::jni {

AsyncConsumer::AsyncConsumer(JavaVM* vm, jobject root, jmethodID materialize, jmethodID complete, Deliver deliver) noexcept
    : storedVm(vm), storedRoot(root), storedMaterialize(materialize), storedComplete(complete), storedDeliver(deliver) {}

polyglue_status AsyncConsumer::create(JNIEnv* env, jobject consumer, Deliver deliver, AsyncConsumer*& result) noexcept {
    JavaVM* vm = nullptr;

    if (consumer == nullptr || env->GetJavaVM(&vm) != JNI_OK) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    const auto type = env->GetObjectClass(consumer);

    if (type == nullptr) {
        env->ExceptionClear();
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }

    const auto materialize = env->GetMethodID(type, "materialize", "([J[[B)I");
    const auto complete = materialize != nullptr ? env->GetMethodID(type, "complete", "(I[B[B[B)V") : nullptr;
    env->DeleteLocalRef(type);

    if (complete == nullptr) {
        env->ExceptionClear();
        return POLYGLUE_INCOMPATIBLE_CONTRACT;
    }

    const auto root = GlobalReferences::create(env, consumer);

    if (root == nullptr) {
        env->ExceptionClear();
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }

    result = new (std::nothrow) AsyncConsumer(vm, root, materialize, complete, deliver);

    if (result == nullptr) {
        GlobalReferences::release(env, root);
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }

    return POLYGLUE_OK;
}

polyglue_status AsyncConsumer::watch(JNIEnv* env, AsyncConsumer* consumer, polyglue_token operation) noexcept {
    consumer->storedOperation = operation;
    polyglue_notification notification{consumer, notify, destroy};
    const auto status = polyglue_async_watch(operation, &notification);

    if (status != POLYGLUE_OK) {
        polyglue_async_operation_release(operation);
        discard(env, consumer);
    }

    return status;
}

void AsyncConsumer::discard(JNIEnv* env, AsyncConsumer* consumer) noexcept {
    GlobalReferences::release(env, consumer->storedRoot);
    delete consumer;
}

void POLYGLUE_CALL AsyncConsumer::notify(void* cookie) noexcept {
    static_cast<AsyncConsumer*>(cookie)->notified = true;
}

void POLYGLUE_CALL AsyncConsumer::destroy(void* cookie) noexcept {
    auto* consumer = static_cast<AsyncConsumer*>(cookie);
    const Thread thread(consumer->storedVm);
    auto* env = thread.environment();

    if (env == nullptr || env->ExceptionCheck()) {
        defer(consumer);
        return;
    }

    consumer->finish(env);
}

void AsyncConsumer::finish(JNIEnv* env) noexcept {
    if (notified) {
        polyglue_error_details* details = nullptr;
        const auto status = storedDeliver(*this, env, storedOperation, &details);
        const auto released = polyglue_async_operation_release(storedOperation);
        const std::unique_ptr<polyglue_error_details, decltype(&polyglue_error_details_destroy)> owned(details, polyglue_error_details_destroy);
        const auto operation = Errors::part(env, owned.get(), 0);
        const auto phase = Errors::part(env, owned.get(), 1);
        const auto message = Errors::part(env, owned.get(), 2);

        // Without memory for the details, Kotlin still receives the status.
        if (env->ExceptionCheck()) {
            env->ExceptionClear();
        }

        const bool complete = operation != nullptr && phase != nullptr && message != nullptr;
        env->CallVoidMethod(storedRoot, storedComplete, Values::statusWord(released == POLYGLUE_OK ? status : released), complete ? operation : nullptr, complete ? phase : nullptr, complete ? message : nullptr);

        if (env->ExceptionCheck()) {
            env->ExceptionClear();
        }

        env->DeleteLocalRef(operation);
        env->DeleteLocalRef(phase);
        env->DeleteLocalRef(message);
    }

    discard(env, this);
}

void AsyncConsumer::defer(AsyncConsumer* consumer) noexcept {
    auto* pending = deferred.load(std::memory_order_relaxed);

    do {
        consumer->storedNext = pending;
    } while (!deferred.compare_exchange_weak(pending, consumer, std::memory_order_release, std::memory_order_relaxed));
}

polyglue_status AsyncConsumer::drain(JNIEnv* env) noexcept {
    JavaVM* vm = nullptr;

    if (env->GetJavaVM(&vm) != JNI_OK) {
        return POLYGLUE_INVALID_STATE;
    }

    auto* pending = deferred.exchange(nullptr, std::memory_order_acquire);

    while (pending != nullptr) {
        auto* consumer = pending;
        pending = consumer->storedNext;

        if (consumer->storedVm == vm) {
            consumer->finish(env);
        } else {
            defer(consumer);
        }
    }

    return POLYGLUE_OK;
}

}  // namespace polyglue::jni

namespace polyglue_jni = polyglue::jni;

extern "C" JNIEXPORT jint JNICALL Java_polyglue_support_AsyncConsumer_nativeCancellation(JNIEnv* env, jclass, jlongArray context, jlongArray sourceWords, jlongArray tokenWords) {
    polyglue_token control{};

    if (!polyglue_jni::Values::readToken(env, context, control) || !polyglue_jni::Values::matches<4>(env, sourceWords) || !polyglue_jni::Values::matches<4>(env, tokenWords)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    polyglue_token source{};
    const auto created = polyglue_cancel_source_create(control, &source);

    if (created != POLYGLUE_OK) {
        return polyglue_jni::Values::statusWord(created);
    }

    polyglue_token token{};
    const auto retained = polyglue_cancel_source_token(source, &token);

    if (retained != POLYGLUE_OK) {
        polyglue_cancel_source_release(source);
        return polyglue_jni::Values::statusWord(retained);
    }

    if (!polyglue_jni::Values::writeToken(env, sourceWords, source) || !polyglue_jni::Values::writeToken(env, tokenWords, token)) {
        polyglue_cancel_token_release(token);
        polyglue_cancel_source_release(source);
        return POLYGLUE_INVALID_ARGUMENT;
    }

    return POLYGLUE_OK;
}

extern "C" JNIEXPORT void JNICALL Java_polyglue_support_AsyncConsumer_nativeReleaseSource(JNIEnv* env, jclass, jlongArray words, jboolean cancel) {
    polyglue_token source{};

    if (!polyglue_jni::Values::readToken(env, words, source)) {
        return;
    }

    if (cancel == JNI_TRUE) {
        polyglue_cancel_source_request(source);
    }

    polyglue_cancel_source_release(source);
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_support_AsyncConsumer_nativeLink(JNIEnv* env, jclass, jlongArray declaredWords, jlongArray sourceWords, jlongArray observerWords) {
    polyglue_token declared{};
    polyglue_token source{};

    if (!polyglue_jni::Values::readToken(env, declaredWords, declared) || !polyglue_jni::Values::readToken(env, sourceWords, source) || !polyglue_jni::Values::matches<4>(env, observerWords)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    polyglue_token observer{};
    const auto linked = polyglue_jni::CancellationLink::link(declared, source, observer);

    if (linked != POLYGLUE_OK) {
        return polyglue_jni::Values::statusWord(linked);
    }

    if (!polyglue_jni::Values::writeToken(env, observerWords, observer)) {
        polyglue_cancel_observer_release(observer);
        return POLYGLUE_INVALID_ARGUMENT;
    }

    return POLYGLUE_OK;
}

extern "C" JNIEXPORT void JNICALL Java_polyglue_support_AsyncConsumer_nativeReleaseObserver(JNIEnv* env, jclass, jlongArray words) {
    polyglue_token observer{};

    if (polyglue_jni::Values::readToken(env, words, observer)) {
        polyglue_cancel_observer_release(observer);
    }
}

extern "C" JNIEXPORT void JNICALL Java_polyglue_support_AsyncConsumer_nativeReleaseToken(JNIEnv* env, jclass, jlongArray words) {
    polyglue_token token{};

    if (polyglue_jni::Values::readToken(env, words, token)) {
        polyglue_cancel_token_release(token);
    }
}
