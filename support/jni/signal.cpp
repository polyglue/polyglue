#include <memory>
#include <polyglue/jni/class-lookup.hpp>
#include <polyglue/jni/global.hpp>
#include <polyglue/jni/member-lookup.hpp>
#include <polyglue/jni/signal.hpp>
#include <polyglue/jni/thread.hpp>
#include <polyglue/runtime-call.hpp>
#include <string>

namespace polyglue::jni {

std::function<void()> Signal::function(const Environment& env, jobject runnable) {
    static const ClassLookup type("java/lang/Runnable");
    // clang-format off
    static const MethodLookup run(type, "run", [](const Environment&) { return std::string("()V"); });
    // clang-format on
    Environment::require(runnable);
    // The thread of the news cannot fail, so the method is found here.
    const auto method = run.get(env);
    const auto target = std::make_shared<const Global>(env, runnable);

    // clang-format off
    return [target, method] {
        const Thread thread;

        if (auto* jni = thread.environment(); jni != nullptr) {
            jni->CallVoidMethod(target->get(), method);
            jni->ExceptionClear();
        }
    };
    // clang-format on
}

void Signal::watch(const Environment& env, abi::Token ticket, jobject runnable, Watch watch) {
    auto owned = std::make_unique<std::function<void()>>(function(env, runnable));
    abi::Notification notification{owned.get(), notify, forget};
    detail::RuntimeCall runtime;
    runtime.require(watch(ticket, &notification, runtime.details()));
    (void)owned.release();
}

void POLYGLUE_CALL Signal::notify(void* data) noexcept {
    (*static_cast<std::function<void()>*>(data))();
}

void POLYGLUE_CALL Signal::forget(void* data) noexcept {
    const std::unique_ptr<std::function<void()>> owned(static_cast<std::function<void()>*>(data));
}

}  // namespace polyglue::jni
