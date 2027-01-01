#ifndef POLYGLUE_C_HOST_CALLS_HPP
#define POLYGLUE_C_HOST_CALLS_HPP

#include <polyglue/value.h>

#include <memory>
#include <polyglue/async-completion.hpp>
#include <polyglue/c/outcall.hpp>
#include <polyglue/host-object.hpp>
#include <utility>

namespace polyglue::c {

// An object of the app written in C: a table of functions and the cookie they receive. It stands beside the interface of the app and never derives from it, so its names meet no method of the IDL.
template <typename Functions>
class HostCalls : public detail::HostObject {
   public:
    HostCalls(const Functions& functions, void* cookie, polyglue_destroy destroy) noexcept : storedFunctions(functions), storedCookie(cookie), storedDestroy(destroy) {}

    ~HostCalls() override {
        if (storedDestroy != nullptr) {
            storedDestroy(storedCookie);
        }
    }

    const Functions& functions() const noexcept { return storedFunctions; }

    // The app keeps the cookie of an object that was never made.
    void abandon() noexcept { storedDestroy = nullptr; }

    // Calls a function of the table for a method.
    template <typename Method, typename Function, typename... Arguments>
    typename Method::Result call(Function function, const Arguments&... arguments) const {
        // clang-format off
        return Outcall<typename Method::Signature>::call(Method::name, [&](auto... values) { return function(storedCookie, values...); }, arguments...);
        // clang-format on
    }

    template <typename Method, typename Function, typename... Arguments>
    void start(Function function, Completion<typename Method::Result> completion, const Arguments&... arguments) const {
        // clang-format off
        Outcall<typename Method::Signature>::start(Method::name, [&](auto... values) { return function(storedCookie, values...); }, std::move(completion), nullptr, arguments...);
        // clang-format on
    }

   private:
    const Functions storedFunctions;
    void* const storedCookie;
    polyglue_destroy storedDestroy;
};

}  // namespace polyglue::c

#endif
