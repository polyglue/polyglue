#ifndef POLYGLUE_C_CREATION_HPP
#define POLYGLUE_C_CREATION_HPP

#include <polyglue/abi.h>
#include <polyglue/value.h>

#include <cstddef>
#include <cstring>
#include <memory>
#include <polyglue/bridge/interface.hpp>
#include <polyglue/c/convert.hpp>
#include <polyglue/c/host-calls.hpp>
#include <polyglue/failure.hpp>
#include <polyglue/object.hpp>
#include <polyglue/runtime.hpp>
#include <polyglue/status.hpp>

namespace polyglue::c {

// Makes the object of a table for the C function of an interface. The app keeps the cookie when the call fails.
template <typename T, typename Object>
class Creation {
   public:
    Creation() = delete;

    template <typename Functions>
    static polyglue_status run(const Functions* functions, void* cookie, polyglue_destroy destroy, const polyglue_token* scope, polyglue_token* object, polyglue_error_details** details) noexcept {
        if (details != nullptr) {
            *details = nullptr;
        }

        try {
            Check::require(complete(functions));
            Check::empty(object);
            const auto implementation = std::make_shared<Object>(*functions, cookie, destroy);

            try {
                *object = detail::Object<T>::host(implementation, scope == nullptr ? detail::Runtime::attachment() : *scope).release();
            } catch (...) {
                static_cast<HostCalls<Functions>&>(*implementation).abandon();
                throw;
            }

            return Status::Ok;
        } catch (...) {
            return detail::Failure::publish(details, detail::Failure::current(bridge::Interface<T>::name, "create"));
        }
    }

   private:
    // A table holds only functions, and each one must be there.
    template <typename Functions>
    static bool complete(const Functions* functions) noexcept {
        if (functions == nullptr) {
            return false;
        }

        for (std::size_t offset = 0; offset < sizeof(Functions); offset += sizeof(void*)) {
            void* function = nullptr;
            std::memcpy(&function, reinterpret_cast<const std::byte*>(functions) + offset, sizeof(function));

            if (function == nullptr) {
                return false;
            }
        }

        return true;
    }
};

}  // namespace polyglue::c

#endif
