#include <polyglue/executor.h>

#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <string_view>
#include <thread>
#include <vector>

namespace polyglue::test {

class ExecutorAffinityTest {
   public:
    static inline thread_local int allocationsBeforeFailure = -1;

#define CHECK(condition)                                                                 \
    do {                                                                                 \
        if (!(condition)) {                                                              \
            std::fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            std::abort();                                                                \
        }                                                                                \
    } while (0)

    // A test scheduler owns accepted tasks and abandons every task it never ran when it is destroyed.
    struct Scheduler {
        std::thread::id thread = std::this_thread::get_id();
        std::vector<abi::Task> queued;
        bool accepting = true;
        int destroys = 0;
        abi::Token other{};
    };

    static inline int runs = 0;
    static inline int abandons = 0;

    static uint8_t POLYGLUE_CALL isCurrent(void* cookie) {
        return static_cast<Scheduler*>(cookie)->thread == std::this_thread::get_id() ? 1 : 0;
    }

    static abi::Status POLYGLUE_CALL submit(void* cookie, abi::Task task) {
        auto& scheduler = *static_cast<Scheduler*>(cookie);

        if (!scheduler.accepting) {
            return Status::ResourceExhausted;
        }

        scheduler.queued.push_back(task);
        return Status::Ok;
    }

    static void POLYGLUE_CALL destroy(void* cookie) {
        auto& scheduler = *static_cast<Scheduler*>(cookie);
        uint8_t current = 0;
        const std::string_view owner = "owner";

        // The runtime destroys executors outside its lock, so a destroy callback may call back into it.
        if (scheduler.other.ticket != 0) {
            CHECK(polyglue_attachment_is_current(scheduler.other, abi::BytesView{reinterpret_cast<const uint8_t*>(owner.data()), owner.size()}, &current, nullptr) == Status::Ok);
        }

        for (const auto task : scheduler.queued) {
            task.abandon(task.data);
        }

        scheduler.queued.clear();
        ++scheduler.destroys;
    }

    static void POLYGLUE_CALL run(void*) {
        ++runs;
    }

    static void POLYGLUE_CALL abandon(void*) {
        ++abandons;
    }

    static abi::Executor executor(Scheduler& scheduler) {
        return abi::Executor{{abi::abiVersion, sizeof(abi::Executor)}, &scheduler, isCurrent, submit, destroy};
    }

    static abi::BytesView name(std::string_view text) {
        return abi::BytesView{reinterpret_cast<const uint8_t*>(text.data()), text.size()};
    }

    static constexpr abi::AbiHeader table{abi::abiVersion, sizeof(abi::AbiHeader)};
    static constexpr abi::ContractId contract{{41}};

    static void POLYGLUE_CALL destroyProvider(void*) {}

    static void testWrongDomainSyncCallsFailBeforeEntry() {
        Scheduler owner;
        const auto ownerExecutor = executor(owner);
        abi::Token context{};
        abi::Token attachment{};
        abi::Token provider{};
        abi::ProviderCall call{};
        CHECK(polyglue_context_open(nullptr, &context, nullptr) == Status::Ok);
        CHECK(polyglue_context_attach(context, &ownerExecutor, abi::entryOwnerThread, &attachment, nullptr) == Status::Ok);
        const abi::ProviderDescriptor descriptor{{abi::abiVersion, sizeof(abi::ProviderDescriptor)}, contract, &table, nullptr, destroyProvider};
        CHECK(polyglue_provider_create(attachment, &descriptor, &provider, nullptr) == Status::Ok);

        std::thread foreign([provider] {
            abi::ProviderCall rejected{};
            CHECK(polyglue_provider_enter(provider, contract, sizeof(table), &rejected, nullptr) == Status::WrongExecutor && rejected.pin.ticket == 0);
        });
        foreign.join();

        CHECK(polyglue_provider_enter(provider, contract, sizeof(table), &call, nullptr) == Status::Ok);
        CHECK(polyglue_provider_leave(call.pin, nullptr) == Status::Ok);
        CHECK(polyglue_provider_release(provider, nullptr) == Status::Ok);
        CHECK(polyglue_context_close(context, nullptr) == Status::DrainPending);
        CHECK(polyglue_attachment_release(attachment, nullptr) == Status::Ok && owner.destroys == 1);
        CHECK(polyglue_context_release(context, nullptr) == Status::Ok);
    }

    static void testAnyThreadAttachmentsAdmitForeignThreads() {
        Scheduler owner;
        const auto ownerExecutor = executor(owner);
        abi::Token context{};
        abi::Token attachment{};
        abi::Token provider{};
        CHECK(polyglue_context_open(nullptr, &context, nullptr) == Status::Ok);
        CHECK(polyglue_context_attach(context, &ownerExecutor, UINT32_C(2), &attachment, nullptr) == Status::InvalidArgument);
        CHECK(polyglue_context_attach(context, &ownerExecutor, abi::entryAnyThread, &attachment, nullptr) == Status::Ok);
        const abi::ProviderDescriptor descriptor{{abi::abiVersion, sizeof(abi::ProviderDescriptor)}, contract, &table, nullptr, destroyProvider};
        CHECK(polyglue_provider_create(attachment, &descriptor, &provider, nullptr) == Status::Ok);

        std::thread foreign([provider] {
            abi::ProviderCall admitted{};
            CHECK(polyglue_provider_enter(provider, contract, sizeof(table), &admitted, nullptr) == Status::Ok);
            CHECK(polyglue_provider_leave(admitted.pin, nullptr) == Status::Ok);
        });
        foreign.join();

        CHECK(polyglue_provider_release(provider, nullptr) == Status::Ok);
        CHECK(polyglue_context_close(context, nullptr) == Status::DrainPending);
        CHECK(polyglue_attachment_release(attachment, nullptr) == Status::Ok && owner.destroys == 1);
        CHECK(polyglue_context_release(context, nullptr) == Status::Ok);
    }

    static void testBindingsResolvePerAttachmentAndOwnAcceptedTasks() {
        Scheduler firstOwner;
        Scheduler secondOwner;
        Scheduler worker;
        Scheduler refusing;
        refusing.accepting = false;
        std::thread([&secondOwner] { secondOwner.thread = std::this_thread::get_id(); }).join();
        const auto firstExecutor = executor(firstOwner);
        const auto secondExecutor = executor(secondOwner);
        const auto workerExecutor = executor(worker);
        const auto refusingExecutor = executor(refusing);
        abi::Token context{};
        abi::Token first{};
        abi::Token second{};
        uint8_t current = 9;
        CHECK(polyglue_context_open(nullptr, &context, nullptr) == Status::Ok);
        CHECK(polyglue_context_attach(context, &firstExecutor, abi::entryOwnerThread, &first, nullptr) == Status::Ok);
        CHECK(polyglue_context_attach(context, &secondExecutor, abi::entryOwnerThread, &second, nullptr) == Status::Ok);
        worker.other = second;

        CHECK(polyglue_attachment_is_current(first, name("owner"), &current, nullptr) == Status::Ok && current == 1);
        CHECK(polyglue_attachment_is_current(second, name("owner"), &current, nullptr) == Status::Ok && current == 0);
        CHECK(polyglue_attachment_is_current(first, name("main"), &current, nullptr) == Status::UnavailablePlatform && current == 0);
        CHECK(polyglue_attachment_bind_executor(first, name("main"), &workerExecutor, nullptr) == Status::Ok);
        CHECK(polyglue_attachment_is_current(first, name("main"), &current, nullptr) == Status::Ok && current == 1);
        CHECK(polyglue_attachment_is_current(second, name("main"), &current, nullptr) == Status::UnavailablePlatform);
        CHECK(polyglue_attachment_is_current(first, name("missing"), &current, nullptr) == Status::InvalidArgument);
        CHECK(polyglue_attachment_bind_executor(first, name("main"), &workerExecutor, nullptr) == Status::InvalidState);
        CHECK(polyglue_attachment_bind_executor(first, name("owner"), &workerExecutor, nullptr) == Status::InvalidState);
        CHECK(polyglue_attachment_bind_executor(first, name("Main"), &workerExecutor, nullptr) == Status::InvalidArgument);
        CHECK(polyglue_attachment_bind_executor(first, name("9lives"), &workerExecutor, nullptr) == Status::InvalidArgument);
        CHECK(polyglue_attachment_bind_executor(first, abi::BytesView{nullptr, 4}, &workerExecutor, nullptr) == Status::InvalidArgument);
        CHECK(polyglue_attachment_bind_executor(second, name("io-pool_2"), &refusingExecutor, nullptr) == Status::Ok);

        const abi::Task task{nullptr, run, abandon};
        CHECK(polyglue_attachment_submit(first, name("main"), task, nullptr) == Status::Ok && worker.queued.size() == 1);
        CHECK(polyglue_attachment_submit(first, name("main"), task, nullptr) == Status::Ok && worker.queued.size() == 2);
        worker.queued.front().run(worker.queued.front().data);
        worker.queued.erase(worker.queued.begin());
        CHECK(polyglue_attachment_submit(second, name("io-pool_2"), task, nullptr) == Status::SchedulerRejected);
        task.abandon(task.data);
        CHECK(polyglue_attachment_submit(first, name("main"), abi::Task{nullptr, nullptr, abandon}, nullptr) == Status::InvalidArgument);

        CHECK(polyglue_attachment_close(first, nullptr) == Status::Ok);
        CHECK(polyglue_attachment_submit(first, name("main"), task, nullptr) == Status::ClosedAttachment);
        CHECK(polyglue_attachment_bind_executor(first, name("late"), &workerExecutor, nullptr) == Status::ClosedAttachment);
        CHECK(polyglue_attachment_release(first, nullptr) == Status::Ok);
        CHECK(firstOwner.destroys == 1 && worker.destroys == 1);
        CHECK(runs == 1 && abandons == 2);

        CHECK(polyglue_context_close(context, nullptr) == Status::DrainPending);
        CHECK(polyglue_attachment_release(second, nullptr) == Status::Ok && secondOwner.destroys == 1 && refusing.destroys == 1);
        CHECK(polyglue_context_release(context, nullptr) == Status::Ok);
    }

    static void testInvalidExecutorsAndFailedBindsKeepCallerOwnership() {
        Scheduler owner;
        Scheduler named;
        const auto ownerExecutor = executor(owner);
        auto invalid = executor(owner);
        abi::Token context{};
        abi::Token attachment{};
        CHECK(polyglue_context_open(nullptr, &context, nullptr) == Status::Ok);
        invalid.submit = nullptr;
        CHECK(polyglue_context_attach(context, &invalid, abi::entryOwnerThread, &attachment, nullptr) == Status::InvalidDescriptor);
        invalid = executor(owner);
        invalid.header.abiVersion = abi::abiVersion + 1;
        CHECK(polyglue_context_attach(context, &invalid, abi::entryOwnerThread, &attachment, nullptr) == Status::IncompatibleAbi);
        CHECK(polyglue_context_attach(context, nullptr, abi::entryOwnerThread, &attachment, nullptr) == Status::InvalidDescriptor);
        CHECK(polyglue_context_attach(context, &ownerExecutor, abi::entryOwnerThread, &attachment, nullptr) == Status::Ok);

        const auto namedExecutor = executor(named);
        abi::Status bound = Status::ResourceExhausted;

        for (int failure = 0; bound == Status::ResourceExhausted; ++failure) {
            allocationsBeforeFailure = failure;
            bound = polyglue_attachment_bind_executor(attachment, name("background-renderer-pool"), &namedExecutor, nullptr);
            allocationsBeforeFailure = -1;
            CHECK(bound == Status::Ok || named.destroys == 0);
        }

        CHECK(bound == Status::Ok);
        CHECK(polyglue_context_close(context, nullptr) == Status::DrainPending);
        CHECK(polyglue_attachment_release(attachment, nullptr) == Status::Ok && owner.destroys == 1 && named.destroys == 1);
        CHECK(polyglue_context_release(context, nullptr) == Status::Ok);
    }
};

}  // namespace polyglue::test

using polyglue::test::ExecutorAffinityTest;

void* operator new(std::size_t size) {
    if (ExecutorAffinityTest::allocationsBeforeFailure == 0) {
        throw std::bad_alloc();
    }

    if (ExecutorAffinityTest::allocationsBeforeFailure > 0) {
        --ExecutorAffinityTest::allocationsBeforeFailure;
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
    ExecutorAffinityTest::testWrongDomainSyncCallsFailBeforeEntry();
    ExecutorAffinityTest::testAnyThreadAttachmentsAdmitForeignThreads();
    ExecutorAffinityTest::testBindingsResolvePerAttachmentAndOwnAcceptedTasks();
    ExecutorAffinityTest::testInvalidExecutorsAndFailedBindsKeepCallerOwnership();
}
