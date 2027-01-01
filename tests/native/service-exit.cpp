#include <polyglue/service.h>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>

namespace polyglue::tests {

// Exit handlers and static destructors of an app may still call or set a service, so the declarations outlive every one of them.
class ServiceExit {
   public:
    static int run() {
        // A handler registered before the first declaration runs after everything the declarations registered.
        check(std::atexit(callServices) == 0);
        check(polyglue_runtime_context(&context, nullptr) == Status::Ok);

        for (const auto* name : {called, published}) {
            check(polyglue_service_declare_function(key(name), abi::serviceLanguageSwift, text("app.Implementation"), refuse, nullptr, nullptr) == Status::Ok);
        }

        return EXIT_SUCCESS;
    }

   private:
    static constexpr auto called = "exit.service.called.by.a.static.destructor";
    static constexpr auto published = "exit.service.published.by.a.static.destructor";
    static constexpr abi::AbiHeader table{abi::abiVersion, sizeof(abi::AbiHeader)};
    static constexpr abi::ContractId contract{{9}};
    static inline abi::Token context{};

    static void check(bool condition) {
        if (!condition) {
            std::fputs("service-exit failed\n", stderr);
            std::abort();
        }
    }

    static abi::BytesView text(const char* value) { return {reinterpret_cast<const std::uint8_t*>(value), std::char_traits<char>::length(value)}; }

    static abi::ServiceKey key(const char* name) { return {text(name), contract, sizeof(table)}; }

    static abi::Status POLYGLUE_CALL refuse(abi::ErrorDetails**) { return Status::ProviderFailed; }

    static void POLYGLUE_CALL keep(void*) {}

    static abi::Status call(const char* name) {
        abi::Token reference{};
        abi::ProviderCall call{};
        check(polyglue_service_get(key(name), &reference, nullptr) == Status::Ok);
        const auto status = polyglue_provider_enter(reference, contract, sizeof(table), &call, nullptr);

        if (status == Status::Ok) {
            check(polyglue_provider_leave(call.pin, nullptr) == Status::Ok);
        }

        check(polyglue_provider_release(reference, nullptr) == Status::Ok);
        return status;
    }

    static void callServices() {
        const abi::ProviderDescriptor descriptor{{abi::abiVersion, sizeof(abi::ProviderDescriptor)}, contract, &table, nullptr, keep, 0, nullptr};
        abi::Token owner{};
        check(call(called) == Status::ProviderFailed && call(called) == Status::MissingService);
        check(polyglue_provider_create(context, &descriptor, &owner, nullptr) == Status::Ok);
        check(polyglue_service_set(key(published), owner, nullptr) == Status::Ok && call(published) == Status::Ok);
    }
};

}  // namespace polyglue::tests

int main() {
    return polyglue::tests::ServiceExit::run();
}
