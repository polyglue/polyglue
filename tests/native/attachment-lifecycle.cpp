#include <polyglue/async.h>
#include <polyglue/executor.h>
#include <polyglue/service.h>

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <thread>

#include "callback-gate.hpp"

namespace polyglue::test {

class AttachmentLifecycleTest {
   public:
    static inline thread_local int allocationsBeforeFailure = -1;

#define CHECK(condition)                                                                 \
    do {                                                                                 \
        if (!(condition)) {                                                              \
            std::fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            std::abort();                                                                \
        }                                                                                \
    } while (0)

    static constexpr abi::AbiHeader table{abi::abiVersion, sizeof(abi::AbiHeader)};
    static constexpr abi::ContractId contract{{31}};
    static inline std::atomic<int> destroys{0};
    static inline int entries = 0;

    static void POLYGLUE_CALL destroy(void*) {
        ++destroys;
    }

    static abi::Status bind(abi::Token scope, abi::Token* owner) {
        const abi::ProviderDescriptor descriptor{{abi::abiVersion, sizeof(abi::ProviderDescriptor)}, contract, &table, nullptr, destroy};
        return polyglue_provider_create(scope, &descriptor, owner, nullptr);
    }

    static uint8_t POLYGLUE_CALL alwaysCurrent(void*) {
        return 1;
    }

    static abi::Status POLYGLUE_CALL rejectTasks(void*, abi::Task) {
        return Status::SchedulerRejected;
    }

    static constexpr abi::Executor ownerExecutor{{abi::abiVersion, sizeof(abi::Executor)}, nullptr, alwaysCurrent, rejectTasks, nullptr};

    static bool empty(abi::Token token) {
        return token.origin[0] == 0 && token.origin[1] == 0 && token.context == 0 && token.ticket == 0;
    }

    static void testAttachmentCloseRevokesAdmissionAndDrainsResumably() {
        abi::Token context{};
        abi::Token attachment{};
        abi::Token owner{};
        abi::Token late{};
        abi::ProviderCall call{};
        abi::ProviderCall rejected{};
        CHECK(polyglue_context_open(nullptr, &context, nullptr) == Status::Ok);
        CHECK(polyglue_context_attach(context, &ownerExecutor, abi::entryOwnerThread, &attachment, nullptr) == Status::Ok && attachment.context == context.context);
        CHECK(polyglue_attachment_await_closed(attachment, 0, nullptr) == Status::InvalidState);
        CHECK(bind(attachment, &owner) == Status::Ok);
        CHECK(polyglue_context_reference(attachment, &late, nullptr) == Status::Ok && late.context == context.context);
        CHECK(polyglue_context_reference_release(late, nullptr) == Status::Ok);
        late = {};
        CHECK(polyglue_provider_enter(owner, contract, sizeof(table), &call, nullptr) == Status::Ok);

        CHECK(polyglue_attachment_close(attachment, nullptr) == Status::DrainPending);
        CHECK(polyglue_attachment_close(attachment, nullptr) == Status::DrainPending);
        CHECK(polyglue_provider_enter(owner, contract, sizeof(table), &rejected, nullptr) == Status::ClosedAttachment);
        CHECK(bind(attachment, &late) == Status::ClosedAttachment && empty(late));
        CHECK(polyglue_context_reference(attachment, &late, nullptr) == Status::ClosedAttachment && empty(late));
        CHECK(polyglue_attachment_await_closed(attachment, 0, nullptr) == Status::DrainPending);
        CHECK(polyglue_attachment_release(attachment, nullptr) == Status::DrainPending);

        std::thread leaving([&call] { CHECK(polyglue_provider_leave(call.pin, nullptr) == Status::Ok); });
        leaving.join();
        CHECK(polyglue_attachment_await_closed(attachment, 0, nullptr) == Status::DrainPending);

        std::thread releasing([owner] { CHECK(polyglue_provider_release(owner, nullptr) == Status::Ok); });
        CHECK(polyglue_attachment_await_closed(attachment, 60000, nullptr) == Status::Ok);
        releasing.join();
        CHECK(destroys == 1);
        CHECK(polyglue_attachment_release(attachment, nullptr) == Status::Ok);
        CHECK(polyglue_attachment_release(attachment, nullptr) == Status::StaleHandle);
        CHECK(polyglue_context_close(context, nullptr) == Status::Ok);
        CHECK(polyglue_context_release(context, nullptr) == Status::Ok);
    }

    static void testContextShutdownClosesEveryAttachmentAndAwaitsTheirRelease() {
        abi::Token context{};
        abi::Token reference{};
        abi::Token first{};
        abi::Token second{};
        abi::Token owner{};
        abi::Token late{};
        CHECK(polyglue_context_open(nullptr, &context, nullptr) == Status::Ok);
        CHECK(polyglue_context_reference(context, &reference, nullptr) == Status::Ok);
        CHECK(polyglue_context_attach(context, &ownerExecutor, abi::entryOwnerThread, &first, nullptr) == Status::Ok);
        CHECK(polyglue_context_attach(reference, &ownerExecutor, abi::entryOwnerThread, &second, nullptr) == Status::Ok);
        CHECK(polyglue_context_await_closed(context, 0, nullptr) == Status::InvalidState);
        CHECK(bind(second, &owner) == Status::Ok);

        CHECK(polyglue_context_close(context, nullptr) == Status::DrainPending);
        CHECK(polyglue_context_attach(reference, &ownerExecutor, abi::entryOwnerThread, &late, nullptr) == Status::ClosedContext && empty(late));
        CHECK(bind(first, &late) == Status::ClosedAttachment);
        CHECK(polyglue_attachment_close(first, nullptr) == Status::Ok);
        CHECK(polyglue_attachment_release(first, nullptr) == Status::Ok);
        CHECK(polyglue_context_await_closed(context, 0, nullptr) == Status::DrainPending);
        CHECK(polyglue_provider_release(owner, nullptr) == Status::Ok);
        CHECK(polyglue_attachment_release(second, nullptr) == Status::Ok);
        CHECK(polyglue_context_await_closed(context, 0, nullptr) == Status::DrainPending);
        CHECK(polyglue_context_reference_release(reference, nullptr) == Status::Ok);
        CHECK(polyglue_context_await_closed(context, 0, nullptr) == Status::Ok);
        CHECK(polyglue_context_release(context, nullptr) == Status::Ok);
        CHECK(polyglue_context_attach(context, &ownerExecutor, abi::entryOwnerThread, &late, nullptr) == Status::StaleHandle);
        CHECK(polyglue_attachment_close(context, nullptr) == Status::WrongHandleKind);
    }

    static abi::Status POLYGLUE_CALL enter(const abi::AsyncInvocation*) {
        ++entries;
        return Status::ProviderFailed;
    }

    static abi::ServiceKey serviceKey() {
        static constexpr std::uint8_t identity[] = "lifecycle.Clock";
        return {{identity, sizeof(identity) - 1}, contract, sizeof(table)};
    }

    static void POLYGLUE_CALL countDestroy(void* data) {
        static_cast<std::atomic<int>*>(data)->fetch_add(1);
    }

    static abi::Status prepare(abi::Token context, abi::Token owner, abi::AsyncPayload& arguments, abi::Token* prepared) {
        return polyglue_async_prepare(context, owner, contract, sizeof(table), contract, enter, &arguments, prepared, nullptr);
    }

    // A close takes the start right and the arguments of every operation prepared for the attachment, and leaves the operations of other providers alone.
    static void testAttachmentCloseRevokesPreparedOperations() {
        abi::Token context{};
        abi::Token attachment{};
        abi::Token hosted{};
        abi::Token native{};
        abi::Token revoked{};
        abi::Token kept{};
        abi::Token late{};
        abi::Token operation{};
        std::atomic<int> released{0};
        entries = 0;
        CHECK(polyglue_context_open(nullptr, &context, nullptr) == Status::Ok);
        CHECK(polyglue_context_attach(context, &ownerExecutor, abi::entryAnyThread, &attachment, nullptr) == Status::Ok);
        CHECK(bind(attachment, &hosted) == Status::Ok && bind(context, &native) == Status::Ok);
        abi::AsyncPayload arguments{&released, countDestroy, 1};
        abi::AsyncPayload others{&released, countDestroy, 1};
        abi::AsyncPayload refused{&released, countDestroy, 1};
        CHECK(prepare(context, hosted, arguments, &revoked) == Status::Ok && prepare(context, native, others, &kept) == Status::Ok);
        CHECK(polyglue_provider_release(hosted, nullptr) == Status::Ok);

        CHECK(polyglue_attachment_close(attachment, nullptr) == Status::Ok && released == 1);
        CHECK(polyglue_async_start(revoked, &operation, nullptr) == Status::ClosedAttachment && operation.ticket == 0 && entries == 0);
        CHECK(polyglue_async_start(revoked, &operation, nullptr) == Status::InvalidState);
        CHECK(polyglue_async_prepared_release(revoked, nullptr) == Status::Ok);
        CHECK(polyglue_attachment_release(attachment, nullptr) == Status::Ok);

        CHECK(polyglue_async_start(kept, &operation, nullptr) == Status::Ok && entries == 1);
        CHECK(polyglue_async_prepared_release(kept, nullptr) == Status::Ok && polyglue_async_operation_release(operation, nullptr) == Status::Ok);

        attachment = {};
        hosted = {};
        CHECK(polyglue_context_attach(context, &ownerExecutor, abi::entryAnyThread, &attachment, nullptr) == Status::Ok && bind(attachment, &hosted) == Status::Ok);
        CHECK(polyglue_attachment_close(attachment, nullptr) == Status::DrainPending);
        CHECK(prepare(context, hosted, refused, &late) == Status::ClosedAttachment && empty(late) && refused.data == &released);
        CHECK(polyglue_async_binding_validate(context, hosted, contract, sizeof(table), nullptr) == Status::ClosedAttachment);
        CHECK(polyglue_provider_release(hosted, nullptr) == Status::Ok && polyglue_provider_release(native, nullptr) == Status::Ok);
        CHECK(polyglue_attachment_release(attachment, nullptr) == Status::Ok);
        CHECK(polyglue_context_close(context, nullptr) == Status::Ok && polyglue_context_release(context, nullptr) == Status::Ok);
    }

    static void POLYGLUE_CALL destroyExecutor(void* data) {
        std::uint8_t present = 0;
        CHECK(polyglue_service_contains(serviceKey(), &present, nullptr) == Status::Ok);
        countDestroy(data);
    }

    static void POLYGLUE_CALL holdSignal(void* data) {
        static_cast<CallbackGate*>(data)->holdCallback();
    }

    static void POLYGLUE_CALL keep(void*) {}

    // The release of an attachment destroys its executor outside the runtime lock, also while the app still holds an observation the host left behind.
    static void testReleaseDestroysTheExecutorOfAnObservingHost() {
        abi::Token context{};
        abi::Token attachment{};
        abi::Token observation{};
        std::atomic<int> executorDestroys{0};
        int data = 0;
        const abi::Executor executor{{abi::abiVersion, sizeof(abi::Executor)}, &executorDestroys, alwaysCurrent, rejectTasks, destroyExecutor};
        abi::Notification notification{&data, keep, keep};
        CHECK(polyglue_runtime_context(&context, nullptr) == Status::Ok);
        CHECK(polyglue_context_attach(context, &executor, abi::entryAnyThread, &attachment, nullptr) == Status::Ok);
        CHECK(polyglue_service_observe(attachment, serviceKey(), &notification, &observation, nullptr) == Status::Ok);
        CHECK(polyglue_attachment_close(attachment, nullptr) == Status::Ok && executorDestroys == 0);
        CHECK(polyglue_attachment_release(attachment, nullptr) == Status::Ok && executorDestroys == 1);
        CHECK(polyglue_service_observation_close(observation, nullptr) == Status::Ok && executorDestroys == 1);
    }

    // A host is closed only after its running service notification returned.
    static void testCloseWaitsForARunningServiceNotification() {
        abi::Token context{};
        abi::Token attachment{};
        abi::Token observation{};
        CallbackGate gate;
        abi::Notification notification{&gate, holdSignal, keep};
        CHECK(polyglue_runtime_context(&context, nullptr) == Status::Ok);
        CHECK(polyglue_context_attach(context, &ownerExecutor, abi::entryAnyThread, &attachment, nullptr) == Status::Ok);
        CHECK(polyglue_service_observe(attachment, serviceKey(), &notification, &observation, nullptr) == Status::Ok);
        std::thread notifier([] { CHECK(polyglue_service_notify(serviceKey(), nullptr) == Status::Ok); });
        gate.waitUntilEntered();
        CHECK(polyglue_attachment_close(attachment, nullptr) == Status::DrainPending);
        CHECK(polyglue_attachment_release(attachment, nullptr) == Status::DrainPending);
        gate.allowReturn();
        CHECK(polyglue_attachment_await_closed(attachment, 60000, nullptr) == Status::Ok);
        notifier.join();
        CHECK(polyglue_attachment_release(attachment, nullptr) == Status::Ok);
        CHECK(polyglue_service_observation_close(observation, nullptr) == Status::Ok);
    }

    static abi::Status POLYGLUE_CALL holdSubmit(void* data, abi::Task task) {
        static_cast<CallbackGate*>(data)->holdCallback();
        task.abandon(task.data);
        return Status::Ok;
    }

    // An executor that is taking a task is in use, so its attachment drains only after the submit returned.
    static void testCloseWaitsForARunningSubmit() {
        abi::Token context{};
        abi::Token attachment{};
        CallbackGate gate;
        const abi::Executor executor{{abi::abiVersion, sizeof(abi::Executor)}, &gate, alwaysCurrent, holdSubmit, nullptr};
        const abi::BytesView owner{reinterpret_cast<const std::uint8_t*>("owner"), 5};
        CHECK(polyglue_context_open(nullptr, &context, nullptr) == Status::Ok);
        CHECK(polyglue_context_attach(context, &executor, abi::entryAnyThread, &attachment, nullptr) == Status::Ok);
        std::thread submitter([&] { CHECK(polyglue_attachment_submit(attachment, owner, abi::Task{&gate, keep, keep}, nullptr) == Status::Ok); });
        gate.waitUntilEntered();
        CHECK(polyglue_attachment_close(attachment, nullptr) == Status::DrainPending);
        gate.allowReturn();
        submitter.join();
        CHECK(polyglue_attachment_close(attachment, nullptr) == Status::Ok && polyglue_attachment_release(attachment, nullptr) == Status::Ok);
        CHECK(polyglue_context_close(context, nullptr) == Status::Ok && polyglue_context_release(context, nullptr) == Status::Ok);
    }

    // The thread that releases the last provider may still be leaving it when the attachment drains, and the executor still ends before the release returns.
    static void testReleaseNeverLeavesTheExecutorToAnotherThread() {
        for (int round = 0; round < 2000; ++round) {
            abi::Token context{};
            abi::Token attachment{};
            abi::Token owner{};
            std::atomic<int> executorDestroys{0};
            const abi::Executor executor{{abi::abiVersion, sizeof(abi::Executor)}, &executorDestroys, alwaysCurrent, rejectTasks, countDestroy};
            CHECK(polyglue_context_open(nullptr, &context, nullptr) == Status::Ok);
            CHECK(polyglue_context_attach(context, &executor, abi::entryAnyThread, &attachment, nullptr) == Status::Ok && bind(attachment, &owner) == Status::Ok);
            std::thread releasing([owner] { CHECK(polyglue_provider_release(owner, nullptr) == Status::Ok); });

            while (polyglue_attachment_close(attachment, nullptr) != Status::Ok) {
                std::this_thread::yield();
            }

            CHECK(polyglue_attachment_release(attachment, nullptr) == Status::Ok && executorDestroys == 1);
            releasing.join();
            CHECK(polyglue_context_close(context, nullptr) == Status::Ok && polyglue_context_release(context, nullptr) == Status::Ok);
        }
    }

    // The longest timeout waits for the drain instead of overflowing into a deadline in the past.
    static void testTheLongestTimeoutWaits() {
        for (const auto timeout : {UINT64_MAX, static_cast<std::uint64_t>(INT64_MAX), static_cast<std::uint64_t>(INT64_MAX) / 1000000}) {
            abi::Token context{};
            abi::Token attachment{};
            abi::Token owner{};
            std::atomic<int> waiting{0};
            CHECK(polyglue_context_open(nullptr, &context, nullptr) == Status::Ok);
            CHECK(polyglue_context_attach(context, &ownerExecutor, abi::entryAnyThread, &attachment, nullptr) == Status::Ok && bind(attachment, &owner) == Status::Ok);
            CHECK(polyglue_context_close(context, nullptr) == Status::DrainPending);
            std::thread contextWaiter([&] { ++waiting; CHECK(polyglue_context_await_closed(context, timeout, nullptr) == Status::Ok); });
            std::thread attachmentWaiter([&] { ++waiting; CHECK(polyglue_attachment_await_closed(attachment, timeout, nullptr) == Status::Ok && polyglue_attachment_release(attachment, nullptr) == Status::Ok); });

            while (waiting != 2) {
                std::this_thread::yield();
            }

            // A wait that returns too early fails its own check while the provider still lives.
            CHECK(polyglue_context_await_closed(context, 20, nullptr) == Status::DrainPending);
            CHECK(polyglue_provider_release(owner, nullptr) == Status::Ok);
            attachmentWaiter.join();
            contextWaiter.join();
            CHECK(polyglue_context_release(context, nullptr) == Status::Ok);
        }
    }

    static void testEveryAttachAllocationFailureRollsBack() {
        abi::Status attached = Status::ResourceExhausted;

        for (int failure = 0; attached == Status::ResourceExhausted; ++failure) {
            abi::Token context{};
            abi::Token attachment{};
            CHECK(polyglue_context_open(nullptr, &context, nullptr) == Status::Ok);
            allocationsBeforeFailure = failure;
            attached = polyglue_context_attach(context, &ownerExecutor, abi::entryOwnerThread, &attachment, nullptr);
            allocationsBeforeFailure = -1;

            if (attached == Status::Ok) {
                CHECK(polyglue_context_close(context, nullptr) == Status::DrainPending);
                CHECK(polyglue_attachment_release(attachment, nullptr) == Status::Ok);
            } else {
                CHECK(attached == Status::ResourceExhausted && empty(attachment));
            }

            CHECK(polyglue_context_close(context, nullptr) == Status::Ok);
            CHECK(polyglue_context_release(context, nullptr) == Status::Ok);
        }
    }
};

}  // namespace polyglue::test

using polyglue::test::AttachmentLifecycleTest;

void* operator new(std::size_t size) {
    if (AttachmentLifecycleTest::allocationsBeforeFailure == 0) {
        throw std::bad_alloc();
    }

    if (AttachmentLifecycleTest::allocationsBeforeFailure > 0) {
        --AttachmentLifecycleTest::allocationsBeforeFailure;
    }

    auto* memory = std::malloc(size == 0 ? 1 : size);

    if (memory == nullptr) {
        throw std::bad_alloc();
    }

    return memory;
}

void operator delete(void* memory) noexcept {
    std::free(memory);
}

void operator delete(void* memory, std::size_t) noexcept {
    std::free(memory);
}

int main() {
    AttachmentLifecycleTest::testAttachmentCloseRevokesAdmissionAndDrainsResumably();
    AttachmentLifecycleTest::testContextShutdownClosesEveryAttachmentAndAwaitsTheirRelease();
    AttachmentLifecycleTest::testAttachmentCloseRevokesPreparedOperations();
    AttachmentLifecycleTest::testReleaseDestroysTheExecutorOfAnObservingHost();
    AttachmentLifecycleTest::testCloseWaitsForARunningServiceNotification();
    AttachmentLifecycleTest::testCloseWaitsForARunningSubmit();
    AttachmentLifecycleTest::testReleaseNeverLeavesTheExecutorToAnotherThread();
    AttachmentLifecycleTest::testTheLongestTimeoutWaits();
    AttachmentLifecycleTest::testEveryAttachAllocationFailureRollsBack();
}
