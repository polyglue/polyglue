#include <polyglue/cancellation.h>
#include <polyglue/jni-async-consumer.hpp>
#include <polyglue/jni-thread.hpp>

#include <new>

namespace polyglue::jni {

AsyncConsumer::AsyncConsumer(JavaVM* vm, jobject root, jmethodID materialize, jmethodID complete, Deliver deliver) noexcept
    : stored_vm(vm), stored_root(root), stored_materialize(materialize), stored_complete(complete), stored_deliver(deliver) {}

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
    const auto complete = materialize != nullptr ? env->GetMethodID(type, "complete", "(I)V") : nullptr;
    env->DeleteLocalRef(type);

    if (complete == nullptr) {
        env->ExceptionClear();
        return POLYGLUE_INCOMPATIBLE_CONTRACT;
    }

    const auto root = env->NewGlobalRef(consumer);

    if (root == nullptr) {
        env->ExceptionClear();
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }

    result = new (std::nothrow) AsyncConsumer(vm, root, materialize, complete, deliver);

    if (result == nullptr) {
        env->DeleteGlobalRef(root);
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }

    return POLYGLUE_OK;
}

polyglue_status AsyncConsumer::watch(JNIEnv* env, AsyncConsumer* consumer, polyglue_token operation) noexcept {
    consumer->stored_operation = operation;
    polyglue_notification notification{consumer, notify, destroy};
    const auto status = polyglue_async_watch(operation, &notification);

    if (status != POLYGLUE_OK) {
        polyglue_async_operation_release(operation);
        discard(env, consumer);
    }

    return status;
}

void AsyncConsumer::discard(JNIEnv* env, AsyncConsumer* consumer) noexcept {
    env->DeleteGlobalRef(consumer->stored_root);
    delete consumer;
}

void POLYGLUE_CALL AsyncConsumer::notify(void* cookie) noexcept {
    static_cast<AsyncConsumer*>(cookie)->notified = true;
}

void POLYGLUE_CALL AsyncConsumer::destroy(void* cookie) noexcept {
    auto* consumer = static_cast<AsyncConsumer*>(cookie);
    const Thread thread(consumer->stored_vm);
    auto* env = thread.environment();

    if (env == nullptr || env->ExceptionCheck()) {
        defer(consumer);
        return;
    }

    consumer->finish(env);
}

void AsyncConsumer::finish(JNIEnv* env) noexcept {
    if (notified) {
        const auto status = stored_deliver(*this, env, stored_operation);
        const auto released = polyglue_async_operation_release(stored_operation);
        env->CallVoidMethod(stored_root, stored_complete, status_word(released == POLYGLUE_OK ? status : released));

        if (env->ExceptionCheck()) {
            env->ExceptionClear();
        }
    }

    discard(env, this);
}

void AsyncConsumer::defer(AsyncConsumer* consumer) noexcept {
    auto* pending = deferred.load(std::memory_order_relaxed);

    do {
        consumer->stored_next = pending;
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
        pending = consumer->stored_next;

        if (consumer->stored_vm == vm) {
            consumer->finish(env);
        } else {
            defer(consumer);
        }
    }

    return POLYGLUE_OK;
}

}  // namespace polyglue::jni

namespace polyglue_jni = polyglue::jni;

extern "C" JNIEXPORT jint JNICALL Java_polyglue_support_AsyncConsumer_nativeCancellation(JNIEnv* env, jclass, jlongArray context, jlongArray source_words, jlongArray token_words) {
    polyglue_token control{};

    if (!polyglue_jni::read_token(env, context, control) || !polyglue_jni::matches<4>(env, source_words) || !polyglue_jni::matches<4>(env, token_words)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    polyglue_token source{};
    const auto created = polyglue_cancel_source_create(control, &source);

    if (created != POLYGLUE_OK) {
        return polyglue_jni::status_word(created);
    }

    polyglue_token token{};
    const auto retained = polyglue_cancel_source_token(source, &token);

    if (retained != POLYGLUE_OK) {
        polyglue_cancel_source_release(source);
        return polyglue_jni::status_word(retained);
    }

    if (!polyglue_jni::write_token(env, source_words, source) || !polyglue_jni::write_token(env, token_words, token)) {
        polyglue_cancel_token_release(token);
        polyglue_cancel_source_release(source);
        return POLYGLUE_INVALID_ARGUMENT;
    }

    return POLYGLUE_OK;
}

extern "C" JNIEXPORT void JNICALL Java_polyglue_support_AsyncConsumer_nativeReleaseSource(JNIEnv* env, jclass, jlongArray words, jboolean cancel) {
    polyglue_token source{};

    if (!polyglue_jni::read_token(env, words, source)) {
        return;
    }

    if (cancel == JNI_TRUE) {
        polyglue_cancel_source_request(source);
    }

    polyglue_cancel_source_release(source);
}

extern "C" JNIEXPORT void JNICALL Java_polyglue_support_AsyncConsumer_nativeReleaseToken(JNIEnv* env, jclass, jlongArray words) {
    polyglue_token token{};

    if (polyglue_jni::read_token(env, words, token)) {
        polyglue_cancel_token_release(token);
    }
}
