#ifndef POLYGLUE_PYTHON_FUNCTION_HPP
#define POLYGLUE_PYTHON_FUNCTION_HPP

#include <Python.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <memory>
#include <optional>
#include <polyglue/async-abi.hpp>
#include <polyglue/bridge/name.hpp>
#include <polyglue/owner.hpp>
#include <polyglue/python/arguments.hpp>
#include <polyglue/python/context.hpp>
#include <polyglue/python/convert.hpp>
#include <polyglue/python/error.hpp>
#include <polyglue/python/guard.hpp>
#include <polyglue/python/handle.hpp>
#include <polyglue/python/method-entry.hpp>
#include <polyglue/python/native-object.hpp>
#include <polyglue/python/pending.hpp>
#include <polyglue/python/ref.hpp>
#include <polyglue/python/unlocked.hpp>
#include <polyglue/python/view.hpp>
#include <tuple>
#include <type_traits>
#include <utility>

namespace polyglue::python {

template <typename Method, typename Signature>
class NativeCall;

// The body of a native function. It reads the arguments, calls the method without the interpreter lock and makes the Python object of its result.
template <typename Method, typename R, typename... Types>
class NativeCall<Method, R(Types...)> {
   public:
    static constexpr bool asynchronous = requires { &Method::start; };
    static constexpr std::size_t count = sizeof...(Types);
    static constexpr bool instance = requires { typename Method::Object; };

    static Ref run(PyObject* self, const std::array<PyObject*, sizeof...(Types)>& objects) { return run(self, objects, std::index_sequence_for<Types...>()); }

   private:
    template <std::size_t... Index>
    static Ref run(PyObject* self, const std::array<PyObject*, sizeof...(Types)>& objects, std::index_sequence<Index...>) {
        Context context;
        // Braces read the arguments in order.
        std::tuple<Native<Types>...> arguments{Convert<Types>::read(objects[Index], context)...};

        // clang-format off
        return invoke([&](auto&& call) {
            if constexpr (instance) {
                const auto token = NativeObject::value<detail::Owner>(self).token();
                const Unlocked unlocked;
                Borrow::run([&](auto&&... values) { call(token, std::forward<decltype(values)>(values)...); }, std::get<Index>(arguments)...);
            } else {
                const Unlocked unlocked;
                Borrow::run(call, std::get<Index>(arguments)...);
            }
        });
        // clang-format on
    }

    template <typename Invoke>
    static Ref invoke(Invoke invoke) {
        if constexpr (asynchronous) {
            std::optional<Future<Native<R>>> future;
            invoke([&](auto&&... values) { future.emplace(detail::AsyncAbi::future<Native<R>>(Method::start(std::move(values)...))); });
            return Handle<Pending>::create(std::make_unique<PendingCall<R>>(Method::name, std::move(*future)));
        } else if constexpr (std::is_void_v<R>) {
            invoke([](auto&&... values) { Method::call(std::move(values)...); });
            return Ref::borrow(Py_None);
        } else {
            std::optional<Native<R>> result;
            invoke([&](auto&&... values) { result.emplace(Method::call(std::move(values)...)); });

            try {
                Context context;
                return Convert<R>::write(*result, context);
            } catch (...) {
                throw Error::refuse(Method::name);
            }
        }
    }
};

// The function of the extension that calls a method, with the names of its parameters in Python.
template <typename Method, bridge::Name... Parameters>
class NativeFunction {
   public:
    static MethodEntry entry(const char* name) noexcept { return {{name, reinterpret_cast<PyCFunction>(reinterpret_cast<void (*)()>(NativeFunction::call)), METH_FASTCALL | METH_KEYWORDS, nullptr}, Call::instance, Call::asynchronous}; }

   private:
    using Call = NativeCall<Method, typename Method::Signature>;
    static constexpr std::array<const char*, Call::count> names = [] {
        std::array<const char*, Call::count> result{Parameters.text...};
        std::fill(result.begin() + sizeof...(Parameters), result.end(), "");
        return result;
    }();

    static PyObject* call(PyObject* self, PyObject* const* values, Py_ssize_t given, PyObject* keywords) noexcept {
        return Guard::run(Method::name, [&] { return Call::run(self, Arguments::read(Method::name, names, values, given, keywords)); });
    }
};

}  // namespace polyglue::python

#endif
