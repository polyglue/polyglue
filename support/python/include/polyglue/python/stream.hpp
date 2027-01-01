#ifndef POLYGLUE_PYTHON_STREAM_HPP
#define POLYGLUE_PYTHON_STREAM_HPP

#include <Python.h>
#include <polyglue/abi.h>

#include <memory>
#include <polyglue/python/context.hpp>
#include <polyglue/python/convert.hpp>
#include <polyglue/python/error.hpp>
#include <polyglue/python/handle.hpp>
#include <polyglue/python/import.hpp>
#include <polyglue/python/raised.hpp>
#include <polyglue/python/ref.hpp>
#include <polyglue/python/stream-reader.hpp>
#include <polyglue/python/stream-writer.hpp>
#include <polyglue/stream-abi.hpp>
#include <polyglue/stream-source.hpp>
#include <polyglue/value-size.hpp>
#include <utility>

namespace polyglue::python {

// A stream is an async iterator in Python, and Python code answers with any async iterable.
template <typename T>
struct Convert<StreamSource<T>> {
    using Value = StreamSource<Native<T>>;

    static Value read(PyObject* object, Context& context) {
        abi::Token source{};
        auto writer = std::make_unique<StreamWriter>(StreamWriter::create(Convert::pack, source));
        auto result = detail::StreamAbi::adopt<Native<T>>(source);
        const auto handle = Handle<StreamWriter>::create(std::move(writer));
        (void)Raised::require(PyObject_CallMethod(Import<"polyglue_support.stream_producer", "StreamProducer">::get(), "start", "OOO", context.loop, handle.get(), object));
        return result;
    }

    static Ref write(Value& value, Context&) {
        const auto reader = Handle<StreamReader>::create(std::make_unique<StreamReader>(detail::StreamAbi::release(value), Convert::unpack));
        return Raised::require(PyObject_CallOneArg(Import<"polyglue_support.stream", "PolyGlueStream">::get(), reader.get()));
    }

   private:
    static Ref unpack(void* item) {
        try {
            Context context;
            return Convert<T>::write(*static_cast<Native<T>*>(item), context);
        } catch (...) {
            throw Error::refuse("");
        }
    }

    static abi::Payload pack(PyObject* item) {
        Context context;
        auto value = std::make_unique<Native<T>>(Convert<T>::read(item, context));
        const auto size = detail::ValueSize::of(*value);
        return {value.release(), Convert::destroy, size};
    }

    static void POLYGLUE_CALL destroy(void* item) noexcept { const std::unique_ptr<Native<T>> owned(static_cast<Native<T>*>(item)); }
};

}  // namespace polyglue::python

#endif
