#ifndef POLYGLUE_DART_JOB_HPP
#define POLYGLUE_DART_JOB_HPP

#include <polyglue/abi.h>

#include <cstdint>
#include <memory>
#include <new>
#include <polyglue/byte-values.hpp>
#include <polyglue/dart-waiter.hpp>

namespace polyglue::dart {

class Attachment;

// One call that native code queued for a Dart implementation. An async job owns its call words until the operation completes. A waiting job borrows the words of a caller on another thread, which waits until the isolate has run the call.
class Job {
   public:
    using Finish = abi::Status(POLYGLUE_CALL*)(Job& job, Status status) noexcept;

    static std::unique_ptr<Job> create(std::uint32_t operation, abi::Token completion, abi::Token execution, std::uint32_t inputWidth, bool inputSlots, std::uint32_t outputWidth, bool outputSlots, Finish finish) noexcept {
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

        job->inputWords = job->storedInput.get();
        job->inputSlots = job->storedInputValues.get();
        job->outputWords = job->storedOutput.get();
        job->outputSlots = job->storedOutputValues.get();
        return job;
    }

    static Job waiting(std::uint32_t operation, const std::uint64_t* input, const detail::ByteValues* inputValues, std::uint64_t* output, detail::ByteValues* outputValues, abi::ErrorDetails** details, Waiter& waiter) noexcept {
        Job job(operation, abi::Token{}, abi::Token{}, nullptr);
        job.inputWords = input;
        job.inputSlots = inputValues;
        job.outputWords = output;
        job.outputSlots = outputValues;
        job.storedDetails = details;
        job.storedWaiter = &waiter;
        return job;
    }

    // A failure the implementation reported keeps its status. A status no completion may carry becomes a provider failure.
    static Status terminal(Status status) noexcept {
        return status <= Status::MissingBinary && status != Status::DrainPending && status != Status::NotReady ? status : Status::ProviderFailed;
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

    abi::Token completion() const noexcept {
        return storedCompletion;
    }

    abi::Token execution() const noexcept {
        return storedExecution;
    }

    std::uint64_t* input() noexcept {
        return storedInput.get();
    }

    detail::ByteValues* inputValues() noexcept {
        return storedInputValues.get();
    }

    const std::uint64_t* inputView() const noexcept {
        return inputWords;
    }

    const detail::ByteValues* inputValuesView() const noexcept {
        return inputSlots;
    }

    std::uint64_t* output() noexcept {
        return outputWords;
    }

    detail::ByteValues* outputValues() noexcept {
        return outputSlots;
    }

    abi::ErrorDetails** details() const noexcept {
        return storedDetails;
    }

    Waiter* waiter() const noexcept {
        return storedWaiter;
    }

    Status finish(Status status) noexcept {
        return static_cast<Status>(storedFinish(*this, status));
    }

    Job* next() const noexcept {
        return storedNext;
    }

    void link(Job* next) noexcept {
        storedNext = next;
    }

   private:
    Job(std::uint32_t operation, abi::Token completion, abi::Token execution, Finish finish) noexcept : storedOperation(operation), storedCompletion(completion), storedExecution(execution), storedFinish(finish) {}

    Attachment* storedAttachment = nullptr;
    std::uint32_t storedKey = 0;
    std::uint32_t storedOperation;
    abi::Token storedCompletion;
    abi::Token storedExecution;
    Finish storedFinish;
    std::unique_ptr<std::uint64_t[]> storedInput;
    std::unique_ptr<detail::ByteValues> storedInputValues;
    std::unique_ptr<std::uint64_t[]> storedOutput;
    std::unique_ptr<detail::ByteValues> storedOutputValues;
    const std::uint64_t* inputWords = nullptr;
    const detail::ByteValues* inputSlots = nullptr;
    std::uint64_t* outputWords = nullptr;
    detail::ByteValues* outputSlots = nullptr;
    abi::ErrorDetails** storedDetails = nullptr;
    Waiter* storedWaiter = nullptr;
    Job* storedNext = nullptr;
};

}  // namespace polyglue::dart

#endif
