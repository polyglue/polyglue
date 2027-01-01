#ifndef POLYGLUE_WIRE_CREATION_HPP
#define POLYGLUE_WIRE_CREATION_HPP

#include <polyglue/wire.h>

#include <memory>
#include <polyglue/bridge/interface.hpp>
#include <polyglue/failure.hpp>
#include <polyglue/object.hpp>
#include <polyglue/status.hpp>
#include <polyglue/wire/host-calls.hpp>
#include <polyglue/wire/reader.hpp>

namespace polyglue::wire {

// Makes the owner of an object of the language for the exported function of an interface.
template <typename T, typename Object>
class Creation {
   public:
    Creation() = delete;

    static abi::Status run(abi::WireObject* request) noexcept {
        request->owner = {};
        request->details = nullptr;

        try {
            Reader::require(request->host != nullptr && request->object != nullptr);
            const auto implementation = std::make_shared<Object>(*request->host, request->object);

            try {
                request->owner = detail::Object<T>::host(implementation, request->attachment).release();
            } catch (...) {
                static_cast<HostCalls&>(*implementation).abandon();
                throw;
            }

            return Status::Ok;
        } catch (...) {
            return detail::Failure::publish(&request->details, detail::Failure::current(bridge::Interface<T>::name, "create"));
        }
    }
};

}  // namespace polyglue::wire

#endif
