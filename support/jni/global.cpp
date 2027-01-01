#include <memory>
#include <polyglue/jni/global.hpp>
#include <polyglue/jni/thread.hpp>
#include <polyglue/runtime-error.hpp>

namespace polyglue::jni {

Global::Global(const Environment& env, jobject object) {
    drain(env.get());

    if (object == nullptr) {
        return;
    }

    auto release = std::make_unique<Deferred>();
    storedReference = env->NewGlobalRef(object);

    if (storedReference == nullptr) {
        env->ExceptionClear();
        throw RuntimeError(Status::ResourceExhausted);
    }

    storedRelease = release.release();
    storedLive.fetch_add(1, std::memory_order_relaxed);
}

Global::~Global() {
    if (storedReference == nullptr) {
        return;
    }

    std::unique_ptr<Deferred> pending(storedRelease);
    const Thread thread;

    if (thread.environment() != nullptr) {
        release(thread.environment(), storedReference);
        return;
    }

    pending->reference = storedReference;
    pending->next = storedDeferred.load(std::memory_order_relaxed);

    while (!storedDeferred.compare_exchange_weak(pending->next, pending.get(), std::memory_order_release, std::memory_order_relaxed)) {
    }

    (void)pending.release();
}

void Global::drain(JNIEnv* env) noexcept {
    std::unique_ptr<Deferred> pending(storedDeferred.exchange(nullptr, std::memory_order_acquire));

    while (pending) {
        release(env, pending->reference);
        pending.reset(pending->next);
    }
}

void Global::release(JNIEnv* env, jobject reference) noexcept {
    env->DeleteGlobalRef(reference);
    storedLive.fetch_sub(1, std::memory_order_relaxed);
}

}  // namespace polyglue::jni
