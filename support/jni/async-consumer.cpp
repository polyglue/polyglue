#include <polyglue/cancellation.h>
#include <polyglue/jni-async-consumer.hpp>
#include <polyglue/jni-thread.hpp>

#include <new>

namespace polyglue::jni {

AsyncConsumer::AsyncConsumer(JavaVM* vm, jobject root, jmethodID materialize, jmethodID complete, Deliver deliver) noexcept
    : vm_(vm), root_(root), materialize_(materialize), complete_(complete), deliver_(deliver) {}

pg_status AsyncConsumer::create(JNIEnv* env, jobject consumer, Deliver deliver, AsyncConsumer*& result) noexcept {
    JavaVM* vm = nullptr;

    if (consumer == nullptr || env->GetJavaVM(&vm) != JNI_OK) {
        return PG_INVALID_ARGUMENT;
    }

    const auto type = env->GetObjectClass(consumer);

    if (type == nullptr) {
        env->ExceptionClear();
        return PG_RESOURCE_EXHAUSTED;
    }

    const auto materialize = env->GetMethodID(type, "materialize", "([J[[B)I");
    const auto complete = materialize != nullptr ? env->GetMethodID(type, "complete", "(I)V") : nullptr;
    env->DeleteLocalRef(type);

    if (complete == nullptr) {
        env->ExceptionClear();
        return PG_INCOMPATIBLE_CONTRACT;
    }

    const auto root = env->NewGlobalRef(consumer);

    if (root == nullptr) {
        env->ExceptionClear();
        return PG_RESOURCE_EXHAUSTED;
    }

    result = new (std::nothrow) AsyncConsumer(vm, root, materialize, complete, deliver);

    if (result == nullptr) {
        env->DeleteGlobalRef(root);
        return PG_RESOURCE_EXHAUSTED;
    }

    return PG_OK;
}

pg_status AsyncConsumer::watch(JNIEnv* env, AsyncConsumer* consumer, pg_token operation) noexcept {
    consumer->operation_ = operation;
    pg_notification notification{consumer, notify, destroy};
    const auto status = pg_async_watch(operation, &notification);

    if (status != PG_OK) {
        pg_async_operation_release(operation);
        discard(env, consumer);
    }

    return status;
}

void AsyncConsumer::discard(JNIEnv* env, AsyncConsumer* consumer) noexcept {
    env->DeleteGlobalRef(consumer->root_);
    delete consumer;
}

void PG_CALL AsyncConsumer::notify(void* cookie) noexcept {
    static_cast<AsyncConsumer*>(cookie)->notified_ = true;
}

void PG_CALL AsyncConsumer::destroy(void* cookie) noexcept {
    auto* consumer = static_cast<AsyncConsumer*>(cookie);
    const Thread thread(consumer->vm_);
    auto* env = thread.environment();

    if (env == nullptr || env->ExceptionCheck()) {
        defer(consumer);
        return;
    }

    consumer->finish(env);
}

void AsyncConsumer::finish(JNIEnv* env) noexcept {
    if (notified_) {
        const auto status = deliver_(*this, env, operation_);
        const auto released = pg_async_operation_release(operation_);
        env->CallVoidMethod(root_, complete_, status_word(released == PG_OK ? status : released));

        if (env->ExceptionCheck()) {
            env->ExceptionClear();
        }
    }

    discard(env, this);
}

void AsyncConsumer::defer(AsyncConsumer* consumer) noexcept {
    auto* pending = deferred_.load(std::memory_order_relaxed);

    do {
        consumer->next_ = pending;
    } while (!deferred_.compare_exchange_weak(pending, consumer, std::memory_order_release, std::memory_order_relaxed));
}

pg_status AsyncConsumer::drain(JNIEnv* env) noexcept {
    JavaVM* vm = nullptr;

    if (env->GetJavaVM(&vm) != JNI_OK) {
        return PG_INVALID_STATE;
    }

    auto* pending = deferred_.exchange(nullptr, std::memory_order_acquire);

    while (pending != nullptr) {
        auto* consumer = pending;
        pending = consumer->next_;

        if (consumer->vm_ == vm) {
            consumer->finish(env);
        } else {
            defer(consumer);
        }
    }

    return PG_OK;
}

}  // namespace polyglue::jni

namespace pg_jni = polyglue::jni;

extern "C" JNIEXPORT jint JNICALL Java_polyglue_support_AsyncConsumer_nativeCancellation(JNIEnv* env, jclass, jlongArray context, jlongArray source_words, jlongArray token_words) {
    pg_token control{};

    if (!pg_jni::read_token(env, context, control) || !pg_jni::matches<4>(env, source_words) || !pg_jni::matches<4>(env, token_words)) {
        return PG_INVALID_ARGUMENT;
    }

    pg_token source{};
    const auto created = pg_cancel_source_create(control, &source);

    if (created != PG_OK) {
        return pg_jni::status_word(created);
    }

    pg_token token{};
    const auto retained = pg_cancel_source_token(source, &token);

    if (retained != PG_OK) {
        pg_cancel_source_release(source);
        return pg_jni::status_word(retained);
    }

    if (!pg_jni::write_token(env, source_words, source) || !pg_jni::write_token(env, token_words, token)) {
        pg_cancel_token_release(token);
        pg_cancel_source_release(source);
        return PG_INVALID_ARGUMENT;
    }

    return PG_OK;
}

extern "C" JNIEXPORT void JNICALL Java_polyglue_support_AsyncConsumer_nativeReleaseSource(JNIEnv* env, jclass, jlongArray words, jboolean cancel) {
    pg_token source{};

    if (!pg_jni::read_token(env, words, source)) {
        return;
    }

    if (cancel == JNI_TRUE) {
        pg_cancel_source_request(source);
    }

    pg_cancel_source_release(source);
}

extern "C" JNIEXPORT void JNICALL Java_polyglue_support_AsyncConsumer_nativeReleaseToken(JNIEnv* env, jclass, jlongArray words) {
    pg_token token{};

    if (pg_jni::read_token(env, words, token)) {
        pg_cancel_token_release(token);
    }
}
