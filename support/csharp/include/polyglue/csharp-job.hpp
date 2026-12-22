#ifndef POLYGLUE_CSHARP_JOB_HPP
#define POLYGLUE_CSHARP_JOB_HPP

#include <polyglue/abi.h>
#include <polyglue/async.h>
#include <polyglue/error-details.h>

#include <cstdint>
#include <memory>
#include <new>
#include <polyglue/byte-values.hpp>
#include <string_view>
#include <vector>

namespace polyglue::csharp {

// One async operation native code started on a C# implementation. It ends exactly once: when C# reports how its task finished, or when the provider entry could not hand it to C#.
class Job {
   public:
    using Finish = abi::Status (*)(Job& job, Status status, abi::ErrorDetails* details) noexcept;

    Job(const Job&) = delete;
    Job& operator=(const Job&) = delete;

    static Job* create(abi::Token completion, abi::Token execution, std::uint32_t outputWidth, std::uint32_t outputSlots, Finish finish, std::string_view operation) noexcept {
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

        return job.release();
    }

    // Completes or fails the operation, ends the implementation's execution and deletes the job. A failure carries details that name the operation, and a status no completion may carry becomes a provider failure.
    static Status end(Job* job, Status status) noexcept {
        abi::ErrorDetails* details = nullptr;

        if (status != Status::Ok) {
            status = status <= Status::MissingBinary && status != Status::DrainPending && status != Status::NotReady ? status : Status::ProviderFailed;
        }

        if (status != Status::Ok && status != Status::Cancelled) {
            const abi::BytesView name{reinterpret_cast<const std::uint8_t*>(job->storedOperation.data()), job->storedOperation.size()};
            polyglue_error_details_publish(&details, status, name, polyglue_error_text("provider"), polyglue_error_text("The C# implementation failed"));
        }

        const auto finished = static_cast<Status>(job->storedFinish(*job, status, details));
        (void)polyglue_async_execution_end(job->storedExecution, nullptr);
        (void)polyglue_async_execution_release(job->storedExecution, nullptr);
        (void)polyglue_async_completion_release(job->storedCompletion, nullptr);
        delete job;
        return finished;
    }

    // Reports whether the caller already cancelled the operation, so C# never starts an implementation nobody waits for.
    bool cancelled() const noexcept {
        std::uint8_t cancelled = 0;
        const auto status = polyglue_async_execution_cancelled(storedExecution, &cancelled, nullptr);
        return status != Status::Ok || cancelled != 0;
    }

    abi::Token completion() const noexcept {
        return storedCompletion;
    }

    abi::Token execution() const noexcept {
        return storedExecution;
    }

    std::uint64_t* output() noexcept {
        return storedOutput.data();
    }

    detail::ByteValues* outputValues() noexcept {
        return storedOutputValues.get();
    }

   private:
    Job(abi::Token completion, abi::Token execution, Finish finish, std::string_view operation) noexcept : storedCompletion(completion), storedExecution(execution), storedFinish(finish), storedOperation(operation) {}

    abi::Token storedCompletion;
    abi::Token storedExecution;
    Finish storedFinish;
    std::string_view storedOperation;
    std::vector<std::uint64_t> storedOutput;
    std::unique_ptr<detail::ByteValues> storedOutputValues;
};

}  // namespace polyglue::csharp

#endif
