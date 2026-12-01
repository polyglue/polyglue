#ifndef POLYGLUE_DART_JOB_HPP
#define POLYGLUE_DART_JOB_HPP

#include <polyglue/abi.h>

#include <cstdint>
#include <memory>
#include <new>
#include <polyglue/byte-values.hpp>

namespace polyglue::dart {

class Attachment;

// One async operation that native code started on a Dart implementation. It holds the arguments in call words until the isolate runs the implementation, then the result words until the operation completes.
class Job {
   public:
    using Finish = polyglue_status(POLYGLUE_CALL*)(Job& job, polyglue_status status) noexcept;

    static std::unique_ptr<Job> create(std::uint32_t operation, polyglue_token completion, polyglue_token execution, std::uint32_t inputWidth, bool inputSlots, std::uint32_t outputWidth, bool outputSlots, Finish finish) noexcept {
        auto job = std::unique_ptr<Job>(new (std::nothrow) Job(operation, completion, execution, finish));

        if (!job) {
            return nullptr;
        }

        job->storedInput.reset(new (std::nothrow) std::uint64_t[inputWidth + 1]());
        job->storedOutput.reset(new (std::nothrow) std::uint64_t[outputWidth + 1]());

        if (!job->storedInput || !job->storedOutput) {
            return nullptr;
        }

        if (inputSlots) {
            job->storedInputValues = detail::ByteValues::create(inputWidth);

            if (!job->storedInputValues) {
                return nullptr;
            }
        }

        if (outputSlots) {
            job->storedOutputValues = detail::ByteValues::create(outputWidth);

            if (!job->storedOutputValues) {
                return nullptr;
            }
        }

        return job;
    }

    // A failure the implementation reported keeps its status. A status no completion may carry becomes a provider failure.
    static polyglue_status terminal(polyglue_status status) noexcept {
        return status <= POLYGLUE_STATUS_LAST && status != POLYGLUE_DRAIN_PENDING && status != POLYGLUE_NOT_READY ? status : POLYGLUE_PROVIDER_FAILED;
    }

    void bind(Attachment* attachment, std::uint32_t key) noexcept {
        storedAttachment = attachment;
        storedKey = key;
    }

    Attachment* attachment() const noexcept {
        return storedAttachment;
    }

    std::uint32_t key() const noexcept {
        return storedKey;
    }

    std::uint32_t operation() const noexcept {
        return storedOperation;
    }

    polyglue_token completion() const noexcept {
        return storedCompletion;
    }

    polyglue_token execution() const noexcept {
        return storedExecution;
    }

    std::uint64_t* input() noexcept {
        return storedInput.get();
    }

    detail::ByteValues* inputValues() noexcept {
        return storedInputValues.get();
    }

    std::uint64_t* output() noexcept {
        return storedOutput.get();
    }

    detail::ByteValues* outputValues() noexcept {
        return storedOutputValues.get();
    }

    polyglue_status finish(polyglue_status status) noexcept {
        return storedFinish(*this, status);
    }

    Job* next() const noexcept {
        return storedNext;
    }

    void link(Job* next) noexcept {
        storedNext = next;
    }

   private:
    Job(std::uint32_t operation, polyglue_token completion, polyglue_token execution, Finish finish) noexcept : storedOperation(operation), storedCompletion(completion), storedExecution(execution), storedFinish(finish) {}

    Attachment* storedAttachment = nullptr;
    std::uint32_t storedKey = 0;
    std::uint32_t storedOperation;
    polyglue_token storedCompletion;
    polyglue_token storedExecution;
    Finish storedFinish;
    std::unique_ptr<std::uint64_t[]> storedInput;
    std::unique_ptr<detail::ByteValues> storedInputValues;
    std::unique_ptr<std::uint64_t[]> storedOutput;
    std::unique_ptr<detail::ByteValues> storedOutputValues;
    Job* storedNext = nullptr;
};

}  // namespace polyglue::dart

#endif
