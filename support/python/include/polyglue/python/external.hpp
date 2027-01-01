#ifndef POLYGLUE_PYTHON_EXTERNAL_HPP
#define POLYGLUE_PYTHON_EXTERNAL_HPP

#include <Python.h>

#include <concepts>
#include <polyglue/bridge/external.hpp>
#include <polyglue/bridge/name.hpp>
#include <polyglue/python/context.hpp>
#include <polyglue/python/convert.hpp>
#include <polyglue/python/import.hpp>
#include <polyglue/python/raised.hpp>
#include <polyglue/python/ref.hpp>
#include <utility>

namespace polyglue::python {

// A type of the app that an adapter of the app converts: its C++ type, its representation and the class of the adapter with its two functions. The adapter loads with the first conversion, because its module may import the generated package.
template <typename T, typename Representation, bridge::Name Module, bridge::Name Adapter, bridge::Name ToRepresentation, bridge::Name FromRepresentation>
struct External {
    using Alias = T;
    using Representative = Representation;

    static Ref lower(PyObject* object) { return run(ToRepresentation.text, object); }
    static Ref raise(PyObject* object) { return run(FromRepresentation.text, object); }

   private:
    // A failure of the adapter becomes a conversion failure.
    static Ref run(const char* name, PyObject* object) {
        const auto function = Raised::require(PyObject_GetAttrString(Import<Module, Adapter>::get(), name));
        return Raised::require(PyObject_CallMethod(Import<"polyglue_support.external_conversion", "ExternalConversion">::get(), "run", "OO", function.get(), object));
    }
};

template <typename T>
    requires requires { typename T::Representative; }
struct Convert<T> {
    using Value = typename T::Alias;

    static Value read(PyObject* object, Context& context) {
        const auto representation = T::lower(object);
        auto value = Convert<typename T::Representative>::read(representation.get(), context);

        // C++ may convert the representation once more, to a type of its own.
        if constexpr (std::same_as<Value, Native<typename T::Representative>>) {
            return value;
        } else {
            return bridge::External<Value>::read(std::move(value));
        }
    }

    static Ref write(const Value& value, Context& context) {
        if constexpr (std::same_as<Value, Native<typename T::Representative>>) {
            return T::raise(Convert<typename T::Representative>::write(value, context).get());
        } else {
            return T::raise(Convert<typename T::Representative>::write(bridge::External<Value>::write(value), context).get());
        }
    }
};

}  // namespace polyglue::python

#endif
