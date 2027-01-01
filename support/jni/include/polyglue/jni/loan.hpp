#ifndef POLYGLUE_JNI_LOAN_HPP
#define POLYGLUE_JNI_LOAN_HPP

#include <polyglue/data.h>

#include <cstddef>
#include <cstdint>
#include <exception>
#include <polyglue/runtime-call.hpp>
#include <polyglue/status.hpp>
#include <span>
#include <type_traits>

namespace polyglue::jni {

// The bytes of a shared buffer that its owner lends to one call. It uses the ticket of the owner itself, because the bytes are writable only while they have no other one.
template <typename Byte>
class Loan {
   public:
    explicit Loan(abi::Token owner) noexcept : storedOwner(owner) {}

    operator std::span<Byte>() const noexcept { return storedView; }

    // Runs the call while the runtime keeps the bytes in place.
    template <typename Call>
    void lend(Call call) {
        Use<Call> use{*this, call, nullptr};
        detail::RuntimeCall runtime;
        abi::Status status;

        if constexpr (std::is_const_v<Byte>) {
            status = polyglue_data_read(storedOwner, Use<Call>::template run<abi::BytesView>, &use, runtime.details());
        } else {
            status = polyglue_data_write(storedOwner, Use<Call>::template run<abi::MutableBytesView>, &use, runtime.details());
        }

        if (use.error) {
            std::rethrow_exception(use.error);
        }

        runtime.require(status);
    }

   private:
    template <typename Call>
    struct Use {
        Loan& loan;
        Call& call;
        std::exception_ptr error;

        template <typename View>
        static abi::Status POLYGLUE_CALL run(void* cookie, View view) noexcept {
            auto& use = *static_cast<Use*>(cookie);
            use.loan.storedView = std::span<Byte>(view.data, static_cast<std::size_t>(view.size));

            try {
                use.call();
                return Status::Ok;
            } catch (...) {
                use.error = std::current_exception();
                return Status::ProviderFailed;
            }
        }
    };

    abi::Token storedOwner;
    std::span<Byte> storedView;
};

}  // namespace polyglue::jni

#endif
