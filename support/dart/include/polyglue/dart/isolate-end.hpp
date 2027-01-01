#ifndef POLYGLUE_DART_ISOLATE_END_HPP
#define POLYGLUE_DART_ISOLATE_END_HPP

#include <polyglue/error-details.h>

#include <chrono>
#include <cstdint>
#include <memory>
#include <polyglue/dart/attachment.hpp>
#include <polyglue/dart/entry.hpp>
#include <polyglue/dart/jobs.hpp>
#include <polyglue/dart/offers.hpp>
#include <polyglue/dart/stream-producer.hpp>
#include <polyglue/dart/text.hpp>

namespace polyglue::dart {

// Closes the attachment of an isolate, in the order the isolate asks for it or after the isolate ended.
class IsolateEnd {
   public:
    IsolateEnd() = delete;

    // Clears the services of the isolate and withdraws its offers. The implementations that leave are released on this thread, which may call Dart.
    static Status closeServices(Attachment& attachment) noexcept {
        const Entry entry(&attachment);
        const auto status = static_cast<Status>(polyglue_attachment_close(attachment.scope(), nullptr));
        return status == Status::Ok || status == Status::DrainPending ? Offers::withdraw(attachment) : status;
    }

    // Deletes the attachment once native code released every object of the isolate.
    static Status detach(std::unique_ptr<Attachment>& attachment, std::uint64_t timeoutMilliseconds) noexcept {
        const auto scope = attachment->scope();
        auto closed = static_cast<Status>(polyglue_attachment_close(scope, nullptr));

        if (closed == Status::DrainPending) {
            closed = static_cast<Status>(polyglue_attachment_await_closed(scope, timeoutMilliseconds, nullptr));
        }

        if (closed != Status::Ok) {
            return closed;
        }

        if (!attachment->awaitDrained(std::chrono::milliseconds(timeoutMilliseconds))) {
            return Status::DrainPending;
        }

        const auto released = static_cast<Status>(polyglue_attachment_release(scope, nullptr));

        if (released == Status::Ok) {
            attachment.reset();
        }

        return released;
    }

    // Releases what an isolate group left open when it ended without closing PolyGlue. An attachment with work still pending stays allocated, because that work may still reach it.
    static void cleanUp(Attachment* ended) noexcept {
        std::unique_ptr<Attachment> attachment(ended);

        while (auto* job = attachment->unfinished()) {
            Jobs::abandon(*attachment, job);
        }

        while (auto* job = attachment->takeJob()) {
            Jobs::abandon(*attachment, job);
        }

        while (const auto producer = attachment->openStream()) {
            abi::ErrorDetails* details = nullptr;
            (void)Text::refuse(&details, Status::ClosedContext, Text::isolateEnded);
            (void)StreamProducer::finish(producer.get(), Status::ClosedContext, details);
        }

        (void)closeServices(*attachment);

        if (detach(attachment, 0) != Status::Ok) {
            (void)attachment.release();
        }
    }
};

}  // namespace polyglue::dart

#endif
