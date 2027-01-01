#ifndef POLYGLUE_JNI_BINDING_HPP
#define POLYGLUE_JNI_BINDING_HPP

#include <jni.h>
#include <polyglue/service.h>

#include <polyglue/jni/environment.hpp>
#include <polyglue/jni/local.hpp>
#include <polyglue/owner.hpp>
#include <polyglue/status.hpp>
#include <string_view>

namespace polyglue::jni {

// What the generic functions of the support, such as ServiceRegistry.get, know of one interface in one language. Each interface adds itself while the app binary loads.
class Binding {
   public:
    Binding(const Binding&) = delete;
    Binding& operator=(const Binding&) = delete;

    static const Binding& find(Environment& env, jclass type);

    // Lets the runtime create the implementations the IDL names.
    static Status bindCreators() noexcept;

    virtual abi::ServiceKey key() const noexcept = 0;

    // An owner of an object that implements the interface, whose coroutines run in the scope when it is not null.
    virtual detail::Owner provide(Environment& env, jobject implementation, jobject scope) const = 0;
    virtual Local<jobject> service(Environment& env) const = 0;
    virtual Local<jobject> open(Environment& env, abi::Token owner) const = 0;

   protected:
    // The factory is the class that creates the implementation the IDL names, or null.
    explicit Binding(std::uint32_t language, const char* name, const char* factory) noexcept;
    ~Binding() = default;

   private:
    static abi::Status POLYGLUE_CALL createKotlin(void* host, abi::ServiceKey key, abi::BytesView implementation, abi::ErrorDetails** details);
    static abi::Status POLYGLUE_CALL createJava(void* host, abi::ServiceKey key, abi::BytesView implementation, abi::ErrorDetails** details);
    static abi::Status create(std::uint32_t language, abi::ServiceKey key, abi::BytesView implementation, abi::ErrorDetails** details) noexcept;

    // Creates the implementation the IDL names and sets it as the service.
    void create() const;

    static inline const Binding* first = nullptr;

    const std::uint32_t storedLanguage;
    const std::string_view storedName;
    const char* const storedFactory;
    const Binding* const storedNext;
};

}  // namespace polyglue::jni

#endif
