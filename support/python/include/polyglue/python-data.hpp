#ifndef POLYGLUE_PYTHON_DATA_HPP
#define POLYGLUE_PYTHON_DATA_HPP

#include <Python.h>
#include <polyglue/abi.h>
#include <polyglue/data.h>
#include <polyglue/service.h>

#include <cstdint>
#include <cstring>
#include <polyglue/data-lease.hpp>
#include <polyglue/python-ref.hpp>
#include <polyglue/python-unlocked.hpp>
#include <polyglue/python-words.hpp>
#include <polyglue/status.hpp>

namespace polyglue::python {

// The shared buffer functions of the support runtime. Shared bytes live in native storage, so Python fills and reads them through explicit copies under scoped leases.
class Data {
   public:
    static PyObject* allocate(PyObject*, PyObject* argument) noexcept {
        const auto size = PyLong_AsUnsignedLongLong(argument);

        if (PyErr_Occurred() != nullptr) {
            return nullptr;
        }

        abi::Token context{};
        abi::Token owner{};
        auto status = polyglue_runtime_context(&context, nullptr);
        status = status == Status::Ok ? polyglue_data_allocate(context, size, &owner, nullptr) : status;
        return Data::tokenResult(status, owner);
    }

    // Copies a bytes-like object into new shared storage, a copy the runtime counts.
    static PyObject* copy(PyObject*, PyObject* argument) noexcept {
        Py_buffer buffer{};

        if (PyObject_GetBuffer(argument, &buffer, PyBUF_SIMPLE) != 0) {
            return nullptr;
        }

        abi::Token context{};
        abi::Token owner{};
        auto status = polyglue_runtime_context(&context, nullptr);
        status = status == Status::Ok ? polyglue_data_copy(context, abi::BytesView{static_cast<const std::uint8_t*>(buffer.buf), static_cast<std::uint64_t>(buffer.len)}, &owner, nullptr) : status;
        PyBuffer_Release(&buffer);
        return Data::tokenResult(status, owner);
    }

    static PyObject* size(PyObject*, PyObject* argument) noexcept {
        abi::Token owner{};

        if (!Words::readToken(argument, owner)) {
            return nullptr;
        }

        std::uint64_t size = 0;
        const auto status = polyglue_data_size(owner, &size, nullptr);
        return Py_BuildValue("(IK)", static_cast<unsigned int>(status), static_cast<unsigned long long>(size));
    }

    // A new reference to the same storage, so a Python implementation keeps a DataRef its caller lent, or hands one to its caller.
    static PyObject* retain(PyObject*, PyObject* argument) noexcept {
        abi::Token owner{};

        if (!Words::readToken(argument, owner)) {
            return nullptr;
        }

        abi::Token retained{};
        return Data::tokenResult(polyglue_data_retain(owner, &retained, nullptr), retained);
    }

    static PyObject* slice(PyObject*, PyObject* arguments) noexcept {
        PyObject* words = nullptr;
        unsigned long long offset = 0;
        unsigned long long length = 0;
        abi::Token owner{};

        if (!PyArg_ParseTuple(arguments, "OKK", &words, &offset, &length) || !Words::readToken(words, owner)) {
            return nullptr;
        }

        abi::Token slice{};
        return Data::tokenResult(polyglue_data_slice(owner, offset, length, &slice, nullptr), slice);
    }

    // Copies the shared bytes out under a read lease.
    static PyObject* read(PyObject*, PyObject* argument) noexcept {
        abi::Token owner{};

        if (!Words::readToken(argument, owner)) {
            return nullptr;
        }

        Ref bytes;
        // clang-format off
        const auto status = detail::DataLease::read(owner, [&bytes](abi::BytesView view) noexcept -> Status {
            bytes = Ref::steal(PyBytes_FromStringAndSize(reinterpret_cast<const char*>(view.data), static_cast<Py_ssize_t>(view.size)));
            return bytes ? Status::Ok : Status::ResourceExhausted;
        });
        // clang-format on

        if (status != Status::Ok) {
            PyErr_Clear();
            return Py_BuildValue("(IO)", static_cast<unsigned int>(status), Py_None);
        }

        return Py_BuildValue("(IN)", static_cast<unsigned int>(status), bytes.release());
    }

    // Copies a bytes-like object into the shared bytes at an offset under a write lease. Bytes past the end fail instead of being cut.
    static PyObject* write(PyObject*, PyObject* arguments) noexcept {
        PyObject* words = nullptr;
        unsigned long long offset = 0;
        Py_buffer buffer{};
        abi::Token owner{};

        if (!PyArg_ParseTuple(arguments, "OKy*", &words, &offset, &buffer)) {
            return nullptr;
        }

        if (!Words::readToken(words, owner)) {
            PyBuffer_Release(&buffer);
            return nullptr;
        }

        const auto length = static_cast<std::uint64_t>(buffer.len);
        // clang-format off
        const auto status = detail::DataLease::write(owner, [&buffer, offset, length](abi::MutableBytesView view) noexcept -> Status {
            if (offset > view.size || length > view.size - offset) {
                return Status::InvalidArgument;
            }

            if (length != 0) {
                std::memcpy(view.data + offset, buffer.buf, static_cast<std::size_t>(length));
            }

            return Status::Ok;
        });
        // clang-format on
        PyBuffer_Release(&buffer);
        return PyLong_FromUnsignedLong(status);
    }

    static PyObject* copyCount(PyObject*, PyObject*) noexcept {
        std::uint64_t copies = 0;
        std::uint64_t bytes = 0;
        polyglue_data_copy_count(&copies, &bytes);
        return Py_BuildValue("(KK)", static_cast<unsigned long long>(copies), static_cast<unsigned long long>(bytes));
    }

    static PyObject* release(PyObject*, PyObject* argument) noexcept {
        abi::Token owner{};

        if (!Words::readToken(argument, owner)) {
            return nullptr;
        }

        // The last release runs the deleter of the storage, which may be foreign code.
        return PyLong_FromUnsignedLong(Unlocked::call(polyglue_data_release, owner, nullptr));
    }

   private:
    static PyObject* tokenResult(abi::Status status, const abi::Token& token) noexcept {
        auto words = Words::token(token);

        if (!words) {
            return nullptr;
        }

        return Py_BuildValue("(IN)", static_cast<unsigned int>(status), words.release());
    }
};

}  // namespace polyglue::python

#endif
