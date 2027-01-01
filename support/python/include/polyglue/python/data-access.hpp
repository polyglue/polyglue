#ifndef POLYGLUE_PYTHON_DATA_ACCESS_HPP
#define POLYGLUE_PYTHON_DATA_ACCESS_HPP

#include <polyglue/abi.h>
#include <polyglue/data.h>

#include <cstddef>
#include <exception>
#include <polyglue/runtime-call.hpp>
#include <polyglue/status.hpp>
#include <span>
#include <type_traits>

namespace polyglue::python {

// Opens shared bytes through the ticket a Python object owns. Only the ticket that made the bytes may write them, so a copy of it would not do.
class DataAccess {
   public:
    template <typename Byte, typename Function>
    static void open(abi::Token owner, Function&& function) {
        Call<Byte, Function> call{function, nullptr};
        detail::RuntimeCall runtime;
        const auto status = [&] {
            if constexpr (std::is_const_v<Byte>) {
                return polyglue_data_read(owner, call.template run<abi::BytesView>, &call, runtime.details());
            } else {
                return polyglue_data_write(owner, call.template run<abi::MutableBytesView>, &call, runtime.details());
            }
        }();

        if (call.error) {
            std::rethrow_exception(call.error);
        }

        runtime.require(status);
    }

   private:
    // What the function throws waits here, because no exception crosses the C ABI.
    template <typename Byte, typename Function>
    struct Call {
        Function& function;
        std::exception_ptr error;

        template <typename View>
        static abi::Status POLYGLUE_CALL run(void* cookie, View view) noexcept {
            auto& call = *static_cast<Call*>(cookie);

            try {
                call.function(std::span<Byte>(view.data, static_cast<std::size_t>(view.size)));
                return Status::Ok;
            } catch (...) {
                call.error = std::current_exception();
                return Status::ProviderFailed;
            }
        }
    };
};

}  // namespace polyglue::python

#endif
