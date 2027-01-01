#ifndef POLYGLUE_PYTHON_CALLBACK_HPP
#define POLYGLUE_PYTHON_CALLBACK_HPP

#include <Python.h>

#include <array>
#include <cstddef>
#include <functional>
#include <memory>
#include <polyglue/async-callback.hpp>
#include <polyglue/bridge/callback-call.hpp>
#include <polyglue/bridge/callback.hpp>
#include <polyglue/bridge/name.hpp>
#include <polyglue/owner.hpp>
#include <polyglue/python/attachment.hpp>
#include <polyglue/python/convert.hpp>
#include <polyglue/python/function.hpp>
#include <polyglue/python/global.hpp>
#include <polyglue/python/loop.hpp>
#include <polyglue/python/method-entry.hpp>
#include <polyglue/python/native-object.hpp>
#include <polyglue/python/outcall.hpp>
#include <polyglue/python/raised.hpp>
#include <type_traits>
#include <utility>

namespace polyglue::python {

// A callback of the IDL: its name, its C++ type, its signature and the positions of the callbacks its function may keep.
template <bridge::Name Identity, typename Function, typename Type, std::size_t... Kept>
struct Callback {
    using Alias = Function;
    using Call = bridge::CallbackCall<Identity, Function, Kept...>;
    using Signature = Type;
};

// The Python function that a callback calls, which its copies share.
template <typename Signature>
class CallbackTarget {
   public:
    CallbackTarget(PyObject* function, PyObject* loop) : storedCode(std::make_shared<const Code>(Code{Global(function), Global(loop)})) {}

    template <typename... Values>
    auto call(const char* name, const Values&... values) const {
        return Outcall<Signature>::call(name, storedCode->function.get(), nullptr, storedCode->loop.get(), values...);
    }

    template <typename Completion, typename Scope, typename... Values>
    void start(const char* name, Completion completion, Scope scope, const Values&... values) const {
        Outcall<Signature>::start(name, storedCode->function.get(), nullptr, storedCode->loop.get(), std::move(completion), std::move(scope), values...);
    }

   private:
    struct Code {
        Global function;
        Global loop;
    };

    std::shared_ptr<const Code> storedCode;
};

template <typename T>
    requires requires { typename T::Alias; typename T::Call; }
struct Convert<T> {
    using Value = typename T::Alias;

    static Value read(PyObject* object, Context&) {
        if (PyCallable_Check(object) == 0) {
            Raised::mismatch("a function", object);
        }

        if (NativeObject::Type::describes(object)) {
            return bridge::Callback<Value>::open(NativeObject::value<detail::Owner>(object).token());
        }

        const auto loop = Loop::required<typename Outcome<Value>::Type>() ? Loop::of(object) : Loop::none();
        const auto owner = bridge::Callback<Value>::host(T::Call::wrap(CallbackTarget<typename T::Signature>(object, loop.get())), Attachment::token());
        return bridge::Callback<Value>::open(owner.token());
    }

    static Ref write(const Value& value, Context&) {
        auto owner = bridge::Callback<Value>::bind(value);
        Attachment::hold(owner.token());
        return NativeObject::create(type(), std::move(owner));
    }

   private:
    template <typename Function>
    struct Outcome;

    template <typename R, typename... Arguments>
    struct Outcome<std::function<R(Arguments...)>> {
        using Type = R;
    };

    template <typename R, typename... Arguments>
    struct Outcome<AsyncCallback<R(Arguments...)>> {
        using Type = Future<R>;
    };

    struct Method : T::Call {
        using Signature = typename T::Signature;
    };

    // The class of the callbacks Python receives, whose objects are functions.
    static PyObject* type() {
        if (storedType == nullptr) {
            const auto function = entry.function();
            const auto members = Raised::require(Py_BuildValue("{sO}", entry.definition.ml_name, function.get()));
            storedType = Raised::require(PyObject_CallFunction(reinterpret_cast<PyObject*>(Py_TYPE(NativeObject::Type::get())), "s(O)O", "Callback", NativeObject::Type::get(), members.get())).release();
        }

        return storedType;
    }

    static inline MethodEntry entry = NativeFunction<Method>::entry("__call__");
    static inline PyObject* storedType = nullptr;
};

}  // namespace polyglue::python

#endif
