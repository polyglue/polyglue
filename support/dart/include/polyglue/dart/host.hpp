#ifndef POLYGLUE_DART_HOST_HPP
#define POLYGLUE_DART_HOST_HPP

#include <polyglue/wire.h>

#include <cstdint>
#include <memory>
#include <new>
#include <polyglue/dart/attachment.hpp>
#include <polyglue/dart/entry.hpp>
#include <polyglue/dart/job.hpp>
#include <polyglue/dart/text.hpp>
#include <polyglue/dart/visit.hpp>
#include <polyglue/dart/waiter.hpp>

namespace polyglue::dart {

// A Dart object or function that native code holds. Dart finds it by its key on the isolate it belongs to.
class Host {
   public:
    Host(Attachment& attachment, std::uint32_t key) noexcept : storedAttachment(attachment), storedKey(key) { attachment.addPending(); }
    Host(const Host&) = delete;
    Host& operator=(const Host&) = delete;

    // Makes the owner of a Dart object through a generated function. Dart keeps the object when this fails.
    static Status implement(Attachment& attachment, abi::Status (*create)(abi::WireObject*), std::uint32_t key, abi::Token& owner, abi::ErrorDetails** details) noexcept {
        auto host = std::unique_ptr<Host>(new (std::nothrow) Host(attachment, key));

        if (!host) {
            return Status::ResourceExhausted;
        }

        abi::WireObject object{&table, host.get(), attachment.scope(), {}, nullptr};
        const auto status = static_cast<Status>(create(&object));

        if (status != Status::Ok) {
            *details = object.details;
            attachment.discardPending();
            return status;
        }

        (void)host.release();
        owner = object.owner;
        return Status::Ok;
    }

    // The key of an object of the isolate behind a reference in a block of values, or 0 for any other object.
    static std::uint32_t keyOf(const Attachment& attachment, std::uint64_t host, std::uint64_t object) noexcept {
        if (static_cast<std::uintptr_t>(host) != reinterpret_cast<std::uintptr_t>(&table)) {
            return 0;
        }

        const auto* own = reinterpret_cast<const Host*>(static_cast<std::uintptr_t>(object));
        return &own->storedAttachment == &attachment ? own->storedKey : 0;
    }

   private:
    // The thread of the isolate runs a synchronous call at once, and a call from another thread waits until the isolate has run it on its event loop.
    static abi::Status POLYGLUE_CALL call(abi::WireRequest* request) noexcept {
        const auto& host = *static_cast<const Host*>(request->object);
        auto& attachment = host.storedAttachment;

        if (request->reply == nullptr) {
            return start(host, *request);
        }

        if (Entry::admits(&attachment)) {
            return attachment.invoke(host.storedKey, *request);
        }

        if (Visit::admits(attachment)) {
            const Visit visit(attachment);
            return attachment.invoke(host.storedKey, *request);
        }

        if (attachment.onIsolate()) {
            return Text::refuse(&request->details, Status::InvalidState, Text::finalizer);
        }

        return wait(host, *request);
    }

    // Native code may start an async call on any thread, so the isolate runs it later on its event loop.
    static Status start(const Host& host, abi::WireRequest& request) noexcept {
        auto job = std::unique_ptr<Job>(new (std::nothrow) Job(host.storedKey, request));

        if (!job) {
            return Status::ResourceExhausted;
        }

        if (!host.storedAttachment.enqueue(job.get())) {
            return Text::refuse(&request.details, Status::ClosedContext, Text::isolateEnded);
        }

        (void)job.release();
        return Status::Ok;
    }

    static Status wait(const Host& host, abi::WireRequest& request) noexcept {
        Waiter waiter;
        Job job(host.storedKey, request, waiter);

        if (!host.storedAttachment.enqueue(&job)) {
            return Text::refuse(&request.details, Status::ClosedContext, Text::isolateEnded);
        }

        auto* waiting = Entry::current();
        return waiting == nullptr ? waiter.wait() : waiting->serveUntil(waiter);
    }

    static void POLYGLUE_CALL destroy(void* object) noexcept {
        const std::unique_ptr<Host> host(static_cast<Host*>(object));
        host->storedAttachment.notifyAndRemovePending(host->storedKey);
    }

    static const abi::WireHost table;

    Attachment& storedAttachment;
    const std::uint32_t storedKey;
};

inline const abi::WireHost Host::table{Host::call, Host::destroy};

}  // namespace polyglue::dart

#endif
