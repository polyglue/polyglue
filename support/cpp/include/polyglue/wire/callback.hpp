#ifndef POLYGLUE_WIRE_CALLBACK_HPP
#define POLYGLUE_WIRE_CALLBACK_HPP

#include <polyglue/wire.h>

#include <cstddef>
#include <memory>
#include <polyglue/bridge/callback-call.hpp>
#include <polyglue/bridge/callback.hpp>
#include <polyglue/bridge/name.hpp>
#include <polyglue/failure.hpp>
#include <polyglue/wire/function.hpp>
#include <polyglue/wire/host-reference.hpp>
#include <polyglue/wire/reader.hpp>
#include <utility>

namespace polyglue::wire {

// The function of the language that a callback calls, which its copies share.
template <typename Result>
class Target {
   public:
    explicit Target(std::shared_ptr<const HostReference> reference) : storedReference(std::move(reference)) {}

    template <typename... Arguments>
    Result call(const char* name, const Arguments&... arguments) const {
        return storedReference->call<Result>(name, 0, arguments...);
    }

    template <typename Completion, typename Scope, typename... Arguments>
    void start(const char* name, Completion completion, Scope scope, const Arguments&... arguments) const {
        storedReference->start<Result>(name, 0, std::move(completion), std::move(scope), arguments...);
    }

   private:
    std::shared_ptr<const HostReference> storedReference;
};

// The exported functions of a callback of the IDL.
template <bridge::Name Identity, typename Type, std::size_t... Kept>
class Callback : public Function<bridge::CallbackCall<Identity, Type, Kept...>> {
   public:
    using Call = bridge::CallbackCall<Identity, Type, Kept...>;

    // Makes the owner of a function of the language.
    static abi::Status implement(abi::WireObject* request) noexcept {
        request->owner = {};
        request->details = nullptr;

        try {
            Reader::require(request->host != nullptr && request->object != nullptr);
            const auto reference = std::make_shared<HostReference>(*request->host, request->object);

            try {
                request->owner = bridge::Callback<Type>::host(Call::wrap(Target<typename Call::Result>(reference)), request->attachment).release();
            } catch (...) {
                reference->abandon();
                throw;
            }

            return Status::Ok;
        } catch (...) {
            return detail::Failure::publish(&request->details, detail::Failure::current(Identity.text, "create"));
        }
    }
};

}  // namespace polyglue::wire

#endif
