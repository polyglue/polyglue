#ifndef POLYGLUE_PYTHON_VIEW_HPP
#define POLYGLUE_PYTHON_VIEW_HPP

#include <Python.h>

#include <concepts>
#include <cstdint>
#include <polyglue/data-ref-abi.hpp>
#include <polyglue/python/context.hpp>
#include <polyglue/python/convert.hpp>
#include <polyglue/python/data-access.hpp>
#include <polyglue/runtime-error.hpp>
#include <span>
#include <type_traits>
#include <utility>

namespace polyglue::python {

// The shared bytes a caller lends to one call. Its Python object is an argument of that call, which keeps the ticket.
template <typename Byte>
class View {
   public:
    explicit View(abi::Token owner) noexcept : storedOwner(owner) {}

    // Calls the function with the bytes, which stay in place until it returns.
    template <typename Function>
    void lend(Function&& function) {
        DataAccess::open<Byte>(storedOwner, function);
    }

   private:
    abi::Token storedOwner;
};

template <typename Byte>
    requires std::same_as<std::remove_const_t<Byte>, std::uint8_t>
struct Convert<std::span<Byte>> {
    using Value = View<Byte>;
    static Value read(PyObject* object, Context&) { return Value(Convert<DataRef>::token(object)); }

    // The bytes a native caller lends to an implementation, which loses them when it returns.
    static Ref write(std::span<Byte> value, Context& context) {
        const auto& loan = context.loans.emplace_back(Bytes{value.data(), value.size()});

        if (loan.status() != Status::Ok) {
            throw RuntimeError(loan.status());
        }

        // Only revoking the loan ends its ticket, so the object may outlive the call.
        return Convert<DataRef>::adopt(detail::DataOwner(loan.owner()));
    }

   private:
    using Bytes = std::conditional_t<std::is_const_v<Byte>, abi::BytesView, abi::MutableBytesView>;
};

// Opens the views among the arguments of a call around it.
class Borrow {
   public:
    template <typename Call>
    static void run(Call&& call) {
        call();
    }

    template <typename Call, typename Byte, typename... Rest>
    static void run(Call&& call, View<Byte>& view, Rest&... rest) {
        view.lend([&](std::span<Byte> bytes) { run([&](auto&&... values) { call(bytes, std::forward<decltype(values)>(values)...); }, rest...); });
    }

    template <typename Call, typename First, typename... Rest>
    static void run(Call&& call, First& first, Rest&... rest) {
        run([&](auto&&... values) { call(std::move(first), std::forward<decltype(values)>(values)...); }, rest...);
    }
};

}  // namespace polyglue::python

#endif
