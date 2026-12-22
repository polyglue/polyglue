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

Status AsyncConsumer::create(JNIEnv* env, jobject consumer, Deliver deliver, AsyncConsumer*& result) noexcept {
    JavaVM* vm = nullptr;

    if (consumer == nullptr || env->GetJavaVM(&vm) != JNI_OK) {
        return Status::InvalidArgument;
    }

    const auto type = env->GetObjectClass(consumer);

    if (type == nullptr) {
        env->ExceptionClear();
        return Status::ResourceExhausted;
    }

    const auto materialize = env->GetMethodID(type, "materialize", "([J[[B)I");
    const auto complete = materialize != nullptr ? env->GetMethodID(type, "complete", "(I[B[B[B)V") : nullptr;
    env->DeleteLocalRef(type);

    if (complete == nullptr) {
        env->ExceptionClear();
        return Status::IncompatibleContract;
    }

    const auto root = GlobalReferences::create(env, consumer);

    if (root == nullptr) {
        env->ExceptionClear();
        return Status::ResourceExhausted;
    }

    result = new (std::nothrow) AsyncConsumer(vm, root, materialize, complete, deliver);

    if (result == nullptr) {
        GlobalReferences::release(env, root);
        return Status::ResourceExhausted;
    }

    return Status::Ok;
}

Status AsyncConsumer::watch(JNIEnv* env, AsyncConsumer* consumer, abi::Token operation) noexcept {
    consumer->storedOperation = operation;
    abi::Notification notification{consumer, notify, destroy};
    const auto status = static_cast<Status>(polyglue_async_watch(operation, &notification, nullptr));

    if (status != Status::Ok) {
        polyglue_async_operation_release(operation, nullptr);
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
        abi::ErrorDetails* details = nullptr;
        const auto status = static_cast<Status>(storedDeliver(*this, env, storedOperation, &details));
        const auto released = polyglue_async_operation_release(storedOperation, nullptr);
        const std::unique_ptr<abi::ErrorDetails, decltype(&polyglue_error_details_destroy)> owned(details, polyglue_error_details_destroy);
        const auto operation = Errors::part(env, owned.get(), 0);
        const auto phase = Errors::part(env, owned.get(), 1);
        const auto message = Errors::part(env, owned.get(), 2);

        // Without memory for the details, Kotlin still receives the status.
        if (env->ExceptionCheck()) {
            env->ExceptionClear();
        }

        const bool complete = operation != nullptr && phase != nullptr && message != nullptr;
        env->CallVoidMethod(storedRoot, storedComplete, Values::statusWord(released == Status::Ok ? status : released), complete ? operation : nullptr, complete ? phase : nullptr, complete ? message : nullptr);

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

Status AsyncConsumer::drain(JNIEnv* env) noexcept {
    JavaVM* vm = nullptr;

    if (env->GetJavaVM(&vm) != JNI_OK) {
        return Status::InvalidState;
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

    return Status::Ok;
}

}  // namespace polyglue::jni

extern "C" JNIEXPORT jint JNICALL Java_polyglue_support_AsyncConsumer_nativeCancellation(JNIEnv* env, jclass, jlongArray context, jlongArray sourceWords, jlongArray tokenWords) {
    polyglue::abi::Token control{};

    if (!polyglue::jni::Values::readToken(env, context, control) || !polyglue::jni::Values::matches<4>(env, sourceWords) || !polyglue::jni::Values::matches<4>(env, tokenWords)) {
        return polyglue::jni::Values::statusWord(polyglue::Status::InvalidArgument);
    }

    polyglue::abi::Token source{};
    const auto created = polyglue_cancel_source_create(control, &source, nullptr);

    if (created != polyglue::Status::Ok) {
        return polyglue::jni::Values::statusWord(created);
    }

    polyglue::abi::Token token{};
    const auto retained = polyglue_cancel_source_token(source, &token, nullptr);

    if (retained != polyglue::Status::Ok) {
        polyglue_cancel_source_release(source, nullptr);
        return polyglue::jni::Values::statusWord(retained);
    }

    if (!polyglue::jni::Values::writeToken(env, sourceWords, source) || !polyglue::jni::Values::writeToken(env, tokenWords, token)) {
        polyglue_cancel_token_release(token, nullptr);
        polyglue_cancel_source_release(source, nullptr);
        return polyglue::jni::Values::statusWord(polyglue::Status::InvalidArgument);
    }

    return polyglue::jni::Values::statusWord(polyglue::Status::Ok);
}

extern "C" JNIEXPORT void JNICALL Java_polyglue_support_AsyncConsumer_nativeReleaseSource(JNIEnv* env, jclass, jlongArray words, jboolean cancel) {
    polyglue::abi::Token source{};

    if (!polyglue::jni::Values::readToken(env, words, source)) {
        return;
    }

    if (cancel == JNI_TRUE) {
        polyglue_cancel_source_request(source, nullptr);
    }

    polyglue_cancel_source_release(source, nullptr);
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_support_AsyncConsumer_nativeLink(JNIEnv* env, jclass, jlongArray declaredWords, jlongArray sourceWords, jlongArray observerWords) {
    polyglue::abi::Token declared{};
    polyglue::abi::Token source{};

    if (!polyglue::jni::Values::readToken(env, declaredWords, declared) || !polyglue::jni::Values::readToken(env, sourceWords, source) || !polyglue::jni::Values::matches<4>(env, observerWords)) {
        return polyglue::jni::Values::statusWord(polyglue::Status::InvalidArgument);
    }

    polyglue::abi::Token observer{};
    const auto linked = polyglue::jni::CancellationLink::link(declared, source, observer);

    if (linked != polyglue::Status::Ok) {
        return polyglue::jni::Values::statusWord(linked);
    }

    if (!polyglue::jni::Values::writeToken(env, observerWords, observer)) {
        polyglue_cancel_observer_release(observer, nullptr);
        return polyglue::jni::Values::statusWord(polyglue::Status::InvalidArgument);
    }

    return polyglue::jni::Values::statusWord(polyglue::Status::Ok);
}

extern "C" JNIEXPORT void JNICALL Java_polyglue_support_AsyncConsumer_nativeReleaseObserver(JNIEnv* env, jclass, jlongArray words) {
    polyglue::abi::Token observer{};

    if (polyglue::jni::Values::readToken(env, words, observer)) {
        polyglue_cancel_observer_release(observer, nullptr);
    }
}

extern "C" JNIEXPORT void JNICALL Java_polyglue_support_AsyncConsumer_nativeReleaseToken(JNIEnv* env, jclass, jlongArray words) {
    polyglue::abi::Token token{};

    if (polyglue::jni::Values::readToken(env, words, token)) {
        polyglue_cancel_token_release(token, nullptr);
    }
}
