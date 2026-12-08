#ifndef POLYGLUE_PYTHON_JOB_HPP
#define POLYGLUE_PYTHON_JOB_HPP

#include <Python.h>
#include <polyglue/abi.h>
#include <polyglue/async.h>
#include <polyglue/error-details.h>

#include <cstdint>
#include <memory>
#include <new>
#include <polyglue/byte-values.hpp>
#include <polyglue/python-ref.hpp>
#include <polyglue/python-words.hpp>
#include <string_view>
#include <vector>

namespace polyglue::python {

// One async operation native code started on a Python implementation. A capsule owns it once Python receives it, and it ends exactly once: when Python finishes it, or with HOST_LOST when Python drops it unfinished.
class Job {
   public:
    using Finish = polyglue_status (*)(Job& job, polyglue_status status, polyglue_error_details* details) noexcept;

    Job(const Job&) = delete;
    Job& operator=(const Job&) = delete;

    static Job* create(polyglue_token completion, polyglue_token execution, std::uint32_t outputWidth, std::uint32_t outputSlots, Finish finish, std::string_view operation) noexcept {
        auto job = std::unique_ptr<Job>(new (std::nothrow) Job(completion, execution, finish, operation));

        if (!job) {
            return nullptr;
        }

        try {
            job->storedOutput.assign(outputWidth, 0);
        } catch (const std::bad_alloc&) {
            return nullptr;
        }

        if (outputSlots != 0) {
            job->storedOutputValues = detail::ByteValues::create(outputSlots);

            if (!job->storedOutputValues) {
                return nullptr;
            }
        }

        job->storedOutputSlots = outputSlots;
        return job.release();
    }

    // A failure the implementation reported keeps its status. A status no completion may carry becomes a provider failure.
    static polyglue_status terminal(polyglue_status status) noexcept {
        return status > POLYGLUE_OK && status <= POLYGLUE_STATUS_LAST && status != POLYGLUE_DRAIN_PENDING && status != POLYGLUE_NOT_READY ? status : POLYGLUE_PROVIDER_FAILED;
    }

    // Hands the job to a capsule, which owns it from here. Without a capsule the job is deleted unended, and the provider entry reports the failure, so the runtime keeps the operation.
    static Ref capsule(Job* job) noexcept {
        auto capsule = Ref::steal(PyCapsule_New(job, Job::name, Job::destroy));

        if (!capsule) {
            PyErr_Clear();
            delete job;
        }

        return capsule;
    }

    // Ends a job Python never received, because its dispatcher failed, with the failure the dispatcher reported.
    static void fail(PyObject* capsule, polyglue_status status, polyglue_error_details* details) noexcept {
        (void)Job::from(capsule)->end(Job::terminal(status), details);
    }

    polyglue_bytes_view operationName() const noexcept {
        return polyglue_bytes_view{reinterpret_cast<const std::uint8_t*>(storedOperation.data()), storedOperation.size()};
    }

    static Job* from(PyObject* capsule) noexcept {
        return static_cast<Job*>(PyCapsule_GetPointer(capsule, Job::name));
    }

    // Reports whether the caller cancelled the operation, so Python skips an implementation nobody waits for.
    static PyObject* cancelled(PyObject*, PyObject* capsule) noexcept {
        auto* job = Job::from(capsule);

        if (job == nullptr) {
            return nullptr;
        }

        std::uint8_t cancelled = 0;
        const auto status = polyglue_async_execution_cancelled(job->storedExecution, &cancelled);
        return PyBool_FromLong(status != POLYGLUE_OK || cancelled != 0 ? 1 : 0);
    }

    // Finishes the job with the outcome Python reports: a status, the result words and byte slots on success, and the message of a failure. Native code completes the operation without the interpreter lock.
    static PyObject* finish(PyObject*, PyObject* arguments) noexcept {
        PyObject* capsule = nullptr;
        unsigned int code = 0;
        PyObject* words = nullptr;
        PyObject* values = nullptr;
        PyObject* message = nullptr;

        if (!PyArg_ParseTuple(arguments, "OIOOO", &capsule, &code, &words, &values, &message)) {
            return nullptr;
        }

        auto* job = Job::from(capsule);

        if (job == nullptr) {
            return nullptr;
        }

        auto status = static_cast<polyglue_status>(code);
        polyglue_error_details* details = nullptr;

        if (status == POLYGLUE_OK && (!Words::read(words, job->storedOutput) || !Words::readValues(values, job->storedOutputValues.get(), job->storedOutputSlots, job->storedKept))) {
            PyErr_Clear();
            status = POLYGLUE_PROVIDER_FAILED;
            polyglue_error_details_publish(&details, status, job->operationName(), polyglue_error_text("result"), polyglue_error_text("The Python implementation returned a value of the wrong type"));
        } else if (status != POLYGLUE_OK) {
            status = Job::terminal(status);
            Py_ssize_t size = 0;
            const char* text = message != Py_None ? PyUnicode_AsUTF8AndSize(message, &size) : nullptr;

            if (text == nullptr) {
                PyErr_Clear();
            } else {
                polyglue_error_details_publish(&details, status, job->operationName(), polyglue_error_text("provider"), polyglue_bytes_view{reinterpret_cast<const std::uint8_t*>(text), static_cast<std::uint64_t>(size)});
            }
        }

        auto* saved = PyEval_SaveThread();
        const auto ended = job->end(status, details);
        PyEval_RestoreThread(saved);
        return PyLong_FromUnsignedLong(ended);
    }

    polyglue_token completion() const noexcept {
        return storedCompletion;
    }

    std::uint64_t* output() noexcept {
        return storedOutput.data();
    }

    detail::ByteValues* outputValues() noexcept {
        return storedOutputValues.get();
    }

   private:
    Job(polyglue_token completion, polyglue_token execution, Finish finish, std::string_view operation) noexcept : storedCompletion(completion), storedExecution(execution), storedFinish(finish), storedOperation(operation) {}

    // Completes or fails the operation once and ends the implementation's execution. A second end only releases its details.
    polyglue_status end(polyglue_status status, polyglue_error_details* details) noexcept {
        if (storedEnded) {
            polyglue_error_details_destroy(details);
            return POLYGLUE_INVALID_STATE;
        }

        storedEnded = true;
        const auto finished = storedFinish(*this, status, details);
        (void)polyglue_async_execution_end(storedExecution);
        (void)polyglue_async_execution_release(storedExecution);
        (void)polyglue_async_completion_release(storedCompletion);
        return finished;
    }

    // The collector drops a job Python never finished, such as one whose event loop closed before it ran.
    static void destroy(PyObject* capsule) noexcept {
        auto* job = static_cast<Job*>(PyCapsule_GetPointer(capsule, Job::name));

        if (job == nullptr) {
            PyErr_Clear();
            return;
        }

        (void)job->end(POLYGLUE_HOST_LOST, nullptr);
        delete job;
    }

    static constexpr const char* name = "polyglue.job";

    polyglue_token storedCompletion;
    polyglue_token storedExecution;
    Finish storedFinish;
    std::string_view storedOperation;
    std::vector<std::uint64_t> storedOutput;
    std::unique_ptr<detail::ByteValues> storedOutputValues;
    std::vector<Ref> storedKept;
    std::uint32_t storedOutputSlots = 0;
    bool storedEnded = false;
};

}  // namespace polyglue::python

#endif
