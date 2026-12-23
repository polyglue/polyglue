#ifndef POLYGLUE_DART_PROVIDER_HPP
#define POLYGLUE_DART_PROVIDER_HPP

#include <polyglue/error-details.h>

#include <cstdint>
#include <memory>
#include <new>
#include <polyglue/dart-entry.hpp>
#include <polyglue/dart-job.hpp>
#include <polyglue/dart-visit.hpp>
#include <span>
#include <string_view>

namespace polyglue::dart {

class Provider {
   public:
    Provider(Attachment* attachment, std::uint32_t key) noexcept : storedAttachment(attachment), storedKey(key) {}

    static void POLYGLUE_CALL destroy(void* cookie) noexcept {
        auto* provider = static_cast<Provider*>(cookie);
        auto* attachment = provider->storedAttachment;
        const auto key = provider->storedKey;
        attachment->removeProvider(provider);
        delete provider;
        attachment->notifyAndRemovePending(key);
    }

    // A failure that never reaches Dart names this operation, and a Dart failure publishes its own details through the dispatcher. The thread of the isolate runs the call at once, and a call from another thread waits until the isolate has run it on its event loop.
    Status call(std::uint32_t operation, std::span<const std::uint64_t> input, std::span<std::uint64_t> output, const detail::ByteValues* inputValues, detail::ByteValues* outputValues, abi::ErrorDetails** details, std::string_view operationName) const noexcept {
        const auto entered = Entry::admits(storedAttachment);
        const auto visits = !entered && Visit::admits(*storedAttachment);

        if (!entered && !visits && storedAttachment->onIsolate()) {
            polyglue_error_details_publish(details, Status::InvalidState, abi::BytesView{reinterpret_cast<const std::uint8_t*>(operationName.data()), operationName.size()}, polyglue_error_text("entry"), polyglue_error_text("A finalizer or a leaf call on the isolate thread cannot run Dart code"));
            return Status::InvalidState;
        }

        abi::ErrorDetails* reported = nullptr;
        const auto away = visits ? &Provider::visit : &Provider::queue;
        const auto run = entered ? &Provider::invoke : away;
        const auto status = (this->*run)(operation, input, output, inputValues, outputValues, &reported);
        const std::unique_ptr<abi::ErrorDetails, decltype(&polyglue_error_details_destroy)> owned(reported, polyglue_error_details_destroy);

        if (status != Status::Ok && owned) {
            const auto reportedOperation = polyglue_error_details_operation(owned.get());
            const auto reportedPhase = polyglue_error_details_phase(owned.get());
            const auto name = reportedOperation.size != 0 ? reportedOperation : abi::BytesView{reinterpret_cast<const std::uint8_t*>(operationName.data()), operationName.size()};
            const auto phase = reportedPhase.size != 0 ? reportedPhase : polyglue_error_text("provider");
            polyglue_error_details_publish(details, status, name, phase, polyglue_error_details_message(owned.get()));
        }

        return status;
    }

    template <typename Table, typename Bind>
    static Status bind(Attachment* attachment, const abi::Token* control, std::uint32_t key, abi::Token* output, const Table& table, Bind bindNative) noexcept {
        if (attachment == nullptr || control == nullptr || key == 0 || output == nullptr) {
            return Status::InvalidArgument;
        }

        if (!attachment->onIsolate()) {
            return Status::InvalidState;
        }

        auto* provider = new (std::nothrow) Provider(attachment, key);

        if (provider == nullptr) {
            return Status::ResourceExhausted;
        }

        try {
            attachment->addProvider(provider, key);
        } catch (const std::bad_alloc&) {
            delete provider;
            return Status::ResourceExhausted;
        }

        attachment->addPending();
        const auto status = static_cast<Status>(bindNative(*control, &table, provider, Provider::destroy, output));

        if (status != Status::Ok) {
            attachment->removeProvider(provider);
            delete provider;
            attachment->discardPending();
            return status;
        }

        return Status::Ok;
    }

    // Answers the key of the Dart implementation a received reference names when it is one of this isolate's own, or 0 for any other implementation.
    static Status ownKey(const Attachment* attachment, abi::Token owner, abi::ContractId contract, std::uint32_t tableSize, std::uint32_t* key) noexcept {
        if (attachment == nullptr || key == nullptr) {
            return Status::InvalidArgument;
        }

        abi::ProviderCall call{};
        const auto entered = static_cast<Status>(polyglue_provider_enter(owner, contract, tableSize, &call, nullptr));

        // Every Dart provider admits any thread, so a provider that refuses this thread belongs to another attachment.
        if (entered == Status::WrongExecutor) {
            *key = 0;
            return Status::Ok;
        }

        if (entered != Status::Ok) {
            return entered;
        }

        *key = attachment->keyOf(call.cookie);
        return static_cast<Status>(polyglue_provider_leave(call.pin, nullptr));
    }

    // Hands an async operation to the isolate. Native code may start it on any thread, so the Dart implementation runs later on the isolate's event loop.
    Status enqueue(std::unique_ptr<Job> job) const noexcept {
        job->bind(storedAttachment, storedKey);

        if (!storedAttachment->enqueue(job.get())) {
            return Status::ClosedContext;
        }

        (void)job.release();
        return Status::Ok;
    }

   private:
    Status invoke(std::uint32_t operation, std::span<const std::uint64_t> input, std::span<std::uint64_t> output, const detail::ByteValues* inputValues, detail::ByteValues* outputValues, abi::ErrorDetails** reported) const noexcept {
        return storedAttachment->invoke(storedKey, operation, input.data(), inputValues, output.data(), outputValues, reported);
    }

    Status visit(std::uint32_t operation, std::span<const std::uint64_t> input, std::span<std::uint64_t> output, const detail::ByteValues* inputValues, detail::ByteValues* outputValues, abi::ErrorDetails** reported) const noexcept {
        const Visit entered(*storedAttachment);
        return invoke(operation, input, output, inputValues, outputValues, reported);
    }

    Status queue(std::uint32_t operation, std::span<const std::uint64_t> input, std::span<std::uint64_t> output, const detail::ByteValues* inputValues, detail::ByteValues* outputValues, abi::ErrorDetails** reported) const noexcept {
        Waiter waiter;
        auto job = Job::waiting(operation, input.data(), inputValues, output.data(), outputValues, reported, waiter);
        job.bind(storedAttachment, storedKey);

        if (!storedAttachment->enqueue(&job)) {
            polyglue_error_details_publish(reported, Status::ClosedContext, abi::BytesView{}, polyglue_error_text("entry"), polyglue_error_text("The isolate that runs this Dart implementation has ended"));
            return Status::ClosedContext;
        }

        auto* waiting = Entry::current();
        return waiting == nullptr ? waiter.wait() : waiting->serveUntil(waiter);
    }

    Attachment* storedAttachment;
    std::uint32_t storedKey;
};

}  // namespace polyglue::dart

#endif
