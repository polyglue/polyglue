#ifndef POLYGLUE_PYTHON_DATA_FUNCTIONS_HPP
#define POLYGLUE_PYTHON_DATA_FUNCTIONS_HPP

#include <Python.h>
#include <polyglue/data.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <polyglue/data-ref-abi.hpp>
#include <polyglue/python/convert.hpp>
#include <polyglue/python/data-access.hpp>
#include <polyglue/python/guard.hpp>
#include <polyglue/python/number.hpp>
#include <polyglue/python/raised.hpp>
#include <polyglue/python/ref.hpp>
#include <polyglue/runtime-call.hpp>
#include <polyglue/runtime-error.hpp>
#include <polyglue/runtime.hpp>
#include <polyglue/status.hpp>
#include <span>
#include <utility>

namespace polyglue::python {

// The functions of PolyGlueData.
class DataFunctions {
   public:
    static constexpr std::array<PyMethodDef, 7> all() noexcept {
        return {{{"data_allocate", DataFunctions::allocate, METH_O, nullptr}, {"data_copy", DataFunctions::copy, METH_O, nullptr}, {"data_copy_count", DataFunctions::copyCount, METH_NOARGS, nullptr}, {"data_size", DataFunctions::size, METH_O, nullptr}, {"data_read", DataFunctions::read, METH_O, nullptr}, {"data_write", DataFunctions::write, METH_VARARGS, nullptr}, {"data_slice", DataFunctions::slice, METH_VARARGS, nullptr}}};
    }

   private:
    // The bytes of a Python object that offers its buffer.
    class Buffer {
       public:
        explicit Buffer(PyObject* object) { Raised::check(PyObject_GetBuffer(object, &storedView, PyBUF_C_CONTIGUOUS) == 0); }
        Buffer(const Buffer&) = delete;
        Buffer& operator=(const Buffer&) = delete;
        ~Buffer() { PyBuffer_Release(&storedView); }

        std::span<const std::uint8_t> bytes() const noexcept { return {static_cast<const std::uint8_t*>(storedView.buf), static_cast<std::size_t>(storedView.len)}; }

       private:
        Py_buffer storedView{};
    };

    // Makes the object of the new ticket that a function of the runtime gives.
    template <typename Function, typename... Arguments>
    static Ref make(Function function, Arguments... arguments) {
        abi::Token owner{};
        detail::RuntimeCall runtime;
        runtime.require(function(arguments..., &owner, runtime.details()));
        return Convert<DataRef>::adopt(detail::DataOwner(owner));
    }

    static PyObject* allocate(PyObject*, PyObject* size) noexcept {
        return Guard::run("PolyGlueData.allocate", [&] { return make(polyglue_data_allocate, detail::Runtime::context(), Number::integer<std::uint64_t>(size)); });
    }

    static PyObject* copy(PyObject*, PyObject* data) noexcept {
        // clang-format off
        return Guard::run("PolyGlueData.copy", [&] {
            const Buffer buffer(data);
            const auto bytes = buffer.bytes();
            return make(polyglue_data_copy, detail::Runtime::context(), abi::BytesView{bytes.data(), bytes.size()});
        });
        // clang-format on
    }

    static PyObject* copyCount(PyObject*, PyObject*) noexcept {
        // clang-format off
        return Guard::run("PolyGlueData.copy_count", [] {
            std::uint64_t copies = 0;
            std::uint64_t bytes = 0;
            polyglue_data_copy_count(&copies, &bytes);
            return Raised::require(Py_BuildValue("(KK)", static_cast<unsigned long long>(copies), static_cast<unsigned long long>(bytes)));
        });
        // clang-format on
    }

    static PyObject* size(PyObject*, PyObject* data) noexcept {
        // clang-format off
        return Guard::run("PolyGlueData.size", [&] {
            std::uint64_t size = 0;
            detail::RuntimeCall runtime;
            runtime.require(polyglue_data_size(Convert<DataRef>::token(data), &size, runtime.details()));
            return Number::integer(size);
        });
        // clang-format on
    }

    static PyObject* read(PyObject*, PyObject* data) noexcept {
        // clang-format off
        return Guard::run("PolyGlueData.to_bytes", [&] {
            Ref result;
            DataAccess::open<const std::uint8_t>(Convert<DataRef>::token(data), [&](std::span<const std::uint8_t> bytes) { result = Raised::require(PyBytes_FromStringAndSize(reinterpret_cast<const char*>(bytes.data()), static_cast<Py_ssize_t>(bytes.size()))); });
            return result;
        });
        // clang-format on
    }

    static PyObject* write(PyObject*, PyObject* arguments) noexcept {
        // clang-format off
        return Guard::run("PolyGlueData.write", [&] {
            PyObject* data = nullptr;
            PyObject* source = nullptr;
            PyObject* offset = nullptr;
            Raised::check(PyArg_ParseTuple(arguments, "OOO", &data, &source, &offset) != 0);
            const Buffer buffer(source);
            const auto start = Number::integer<std::uint64_t>(offset);
            const auto bytes = buffer.bytes();
            DataAccess::open<std::uint8_t>(Convert<DataRef>::token(data), [&](std::span<std::uint8_t> target) {
                if (start > target.size() || bytes.size() > target.size() - start) {
                    throw RuntimeError(Status::InvalidArgument);
                }

                std::ranges::copy(bytes, target.begin() + static_cast<std::ptrdiff_t>(start));
            });
            return Ref::borrow(Py_None);
        });
        // clang-format on
    }

    static PyObject* slice(PyObject*, PyObject* arguments) noexcept {
        // clang-format off
        return Guard::run("PolyGlueData.slice", [&] {
            PyObject* data = nullptr;
            PyObject* offset = nullptr;
            PyObject* length = nullptr;
            Raised::check(PyArg_ParseTuple(arguments, "OOO", &data, &offset, &length) != 0);
            return make(polyglue_data_slice, Convert<DataRef>::token(data), Number::integer<std::uint64_t>(offset), Number::integer<std::uint64_t>(length));
        });
        // clang-format on
    }
};

}  // namespace polyglue::python

#endif
