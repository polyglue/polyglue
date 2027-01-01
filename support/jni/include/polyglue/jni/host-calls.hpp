#ifndef POLYGLUE_JNI_HOST_CALLS_HPP
#define POLYGLUE_JNI_HOST_CALLS_HPP

#include <jni.h>

#include <memory>
#include <polyglue/async-completion.hpp>
#include <polyglue/host-object.hpp>
#include <polyglue/jni/class.hpp>
#include <polyglue/jni/global.hpp>
#include <polyglue/jni/invocation.hpp>
#include <polyglue/jni/work.hpp>
#include <utility>

namespace polyglue::jni {

// Names the object of the JVM behind an implementation, so its language gets its own object back.
class HostIdentity {
   public:
    virtual ~HostIdentity() = default;
    virtual jobject hostObject() const noexcept = 0;
};

// An object of the JVM that implements an interface. It stands beside the interface of the app and never derives from it, so its names meet no method of the IDL.
template <typename T, typename Language>
class HostCalls : public detail::HostObject, public HostIdentity {
   public:
    HostCalls(const Environment& env, jobject object, jobject scope) : storedObject(std::make_shared<const Global>(env, object)), storedScope(env, scope) {}

    jobject hostObject() const noexcept final { return storedObject->get(); }

    template <typename Method, typename Signature = typename Method::Signature, typename... Values>
    typename Method::Result call(const char* name, const Values&... values) const {
        static const MethodLookup method(Class<T, Language>::type(), name, Invocation<Language, Signature>::descriptor);
        return Invocation<Language, Signature>::call(storedObject->get(), method, values...);
    }

    template <typename Method, typename Signature = typename Method::Signature, typename... Values>
    void start(const char* name, Completion<typename Method::Result> completion, const Values&... values) const {
        // clang-format off
        static const MethodLookup method(Class<T, Language>::type(), name, [](const Environment& env) { return Invocation<Language, Signature>::asyncDescriptor(env, Language::continuation); });
        // clang-format on
        const Thread thread;
        Environment env(thread.require());
        // A Kotlin implementation can be its own coroutine scope.
        Work::run<Language>(env, std::make_unique<PendingWork<Language, Signature>>(storedObject, method, std::move(completion), nullptr, values...), storedScope.get() != nullptr ? storedScope.get() : storedObject->get());
    }

   private:
    const std::shared_ptr<const Global> storedObject;
    const Global storedScope;
};

}  // namespace polyglue::jni

#endif
