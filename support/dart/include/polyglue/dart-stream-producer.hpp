#ifndef POLYGLUE_DART_STREAM_PRODUCER_HPP
#define POLYGLUE_DART_STREAM_PRODUCER_HPP

#include <polyglue/abi.h>
#include <polyglue/error-details.h>
#include <polyglue/service.h>
#include <polyglue/stream.h>

#include <cstdint>
#include <memory>
#include <mutex>
#include <new>
#include <polyglue/dart-attachment.hpp>
#include <polyglue/dart-failure.hpp>
#include <utility>

namespace polyglue::dart {

// The producer of one stream a Dart implementation returned. The native stream keeps an armed watch until its reader goes, which can be long after the isolate detached, so each watch holds the producer, and the producer forgets its attachment when the stream ends.
class StreamProducer : public std::enable_shared_from_this<StreamProducer> {
   public:
    // Creates the stream and watches for a reader that leaves, which posts the key. The attachment keeps the producer until the stream ends, and the source goes to native code.
    static Status create(Attachment* attachment, std::uint32_t key, StreamProducer** output, abi::Token* source) noexcept {
        if (attachment == nullptr || key == 0 || output == nullptr || source == nullptr) {
            return Status::InvalidArgument;
        }

        abi::Token context{};
        const auto opened = static_cast<Status>(polyglue_runtime_context(&context, nullptr));

        if (opened != Status::Ok) {
            return opened;
        }

        abi::Token token{};
        const auto created = static_cast<Status>(polyglue_stream_create(context, abi::streamDefaultCapacity, &token, source, nullptr));

        if (created != Status::Ok) {
            return created;
        }

        const auto status = keep(attachment, key, token, output);

        if (status != Status::Ok) {
            (void)polyglue_stream_release(token, nullptr);
            (void)polyglue_stream_release(std::exchange(*source, {}), nullptr);
        }

        return status;
    }

    abi::Token token() const noexcept {
        return storedToken;
    }

    // Posts the key once when the reader asks for an item and has room for it, or when it leaves.
    Status watchDemand(std::uint32_t key) const noexcept {
        return watch(weak_from_this().lock(), key, polyglue_stream_producer_watch);
    }

    // Ends the stream with the status, and with the details when there are any, which this call takes. The producer is destroyed once its last watch has gone.
    static Status finish(StreamProducer* producer, Status status, abi::ErrorDetails* details) noexcept {
        auto failure = Failure::own(details);
        auto* attachment = producer->detach();
        const auto kept = attachment == nullptr ? nullptr : attachment->removeStream(producer);

        if (!kept) {
            return Status::InvalidState;
        }

        const auto ended = failure ? polyglue_stream_fail(producer->storedToken, failure.release(), nullptr) : polyglue_stream_end(producer->storedToken, status, nullptr);
        const auto released = polyglue_stream_release(producer->storedToken, nullptr);
        return static_cast<Status>(ended != Status::Ok ? ended : released);
    }

    explicit StreamProducer(Attachment* attachment, abi::Token token) noexcept : storedAttachment(attachment), storedToken(token) {}

   private:
    // One armed notification of the stream, which keeps the producer alive.
    struct Watch {
        std::shared_ptr<const StreamProducer> producer;
        std::uint32_t key;

        static void POLYGLUE_CALL notify(void* data) noexcept {
            const auto* watch = static_cast<const Watch*>(data);
            watch->producer->wake(watch->key);
        }

        static void POLYGLUE_CALL destroy(void* data) noexcept {
            delete static_cast<Watch*>(data);
        }
    };

    static Status keep(Attachment* attachment, std::uint32_t key, abi::Token token, StreamProducer** output) noexcept {
        try {
            const auto producer = std::make_shared<StreamProducer>(attachment, token);
            const auto watched = watch(producer, key, polyglue_stream_producer_cancel_watch);

            if (watched != Status::Ok) {
                return watched;
            }

            attachment->addStream(producer);
            *output = producer.get();
            return Status::Ok;
        } catch (const std::bad_alloc&) {
            return Status::ResourceExhausted;
        }
    }

    template <typename Arm>
    static Status watch(std::shared_ptr<const StreamProducer> producer, std::uint32_t key, Arm arm) noexcept {
        const auto token = producer->storedToken;
        auto* pending = new (std::nothrow) Watch{std::move(producer), key};

        if (pending == nullptr) {
            return Status::ResourceExhausted;
        }

        abi::Notification notification{pending, Watch::notify, Watch::destroy};
        const auto status = static_cast<Status>(arm(token, &notification, nullptr));

        if (status != Status::Ok) {
            delete pending;
        }

        return status;
    }

    // The attachment counts the post, so detaching waits until this thread has left it.
    void wake(std::uint32_t key) const noexcept {
        Attachment* attachment = nullptr;

        {
            const std::lock_guard lock(storedMutex);
            attachment = storedAttachment;

            if (attachment == nullptr) {
                return;
            }

            attachment->addPending();
        }

        attachment->notifyAndRemovePending(key);
    }

    Attachment* detach() noexcept {
        const std::lock_guard lock(storedMutex);
        return std::exchange(storedAttachment, nullptr);
    }

    mutable std::mutex storedMutex;
    Attachment* storedAttachment;
    const abi::Token storedToken;
};

}  // namespace polyglue::dart

#endif
