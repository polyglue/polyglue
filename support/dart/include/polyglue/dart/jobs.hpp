#ifndef POLYGLUE_DART_JOBS_HPP
#define POLYGLUE_DART_JOBS_HPP

#include <polyglue/async.h>

#include <memory>
#include <polyglue/dart/attachment.hpp>
#include <polyglue/dart/job.hpp>
#include <polyglue/dart/text.hpp>

namespace polyglue::dart {

// Runs the calls that other threads queued for an isolate, and ends the ones it accepted.
class Jobs {
   public:
    Jobs() = delete;

    // Runs on the event loop of the isolate. Dart starts an async call here and ends it later. A call its caller already cancelled fails before Dart starts the work.
    static void run(Attachment& attachment) noexcept {
        while (auto* job = attachment.takeJob()) {
            if (job->waiter() != nullptr) {
                attachment.answer(*job);
                continue;
            }

            if (cancelled(*job)) {
                fail(attachment, job, Status::Cancelled, polyglue_text(Text::cancelled));
                continue;
            }

            (void)attachment.invoke(job->key(), job->request(), job);
        }
    }

    // Completes a call with the block of its result. When native code refuses the result, the call goes on and Dart fails it with the reason.
    static Status complete(Attachment& attachment, Job* job, abi::BytesView result, abi::ErrorDetails** details) noexcept {
        const auto completion = job->request().completion;
        const auto status = static_cast<Status>(result.data == nullptr ? polyglue_async_complete(completion, nullptr, 0, details) : polyglue_async_complete(completion, &result, sizeof(result), details));

        if (status == Status::Ok) {
            end(attachment, job);
        }

        return status;
    }

    static void fail(Attachment& attachment, Job* job, Status status, abi::BytesView message) noexcept {
        (void)polyglue_async_fail(job->request().completion, status, message, nullptr);
        end(attachment, job);
    }

    // Ends a call of an isolate that no longer runs, so its caller learns why.
    static void abandon(Attachment& attachment, Job* job) noexcept {
        if (job->waiter() == nullptr) {
            fail(attachment, job, Status::ClosedContext, polyglue_text(Text::isolateEnded));
            return;
        }

        attachment.finish(*job, Text::refuse(&job->request().details, Status::ClosedContext, Text::isolateEnded));
    }

   private:
    static void end(Attachment& attachment, Job* job) noexcept {
        const std::unique_ptr<Job> owned(job);
        attachment.retire(job);
        (void)polyglue_async_end(job->request().completion, nullptr);
        attachment.discardPending();
    }

    static bool cancelled(const Job& job) noexcept {
        std::uint8_t cancelled = 0;
        const auto status = polyglue_async_cancelled(job.request().completion, &cancelled, nullptr);
        return status != Status::Ok || cancelled != 0;
    }
};

}  // namespace polyglue::dart

#endif
