#include <polyglue/executor.h>

#include <cstdio>
#include <cstdlib>
#include <thread>

namespace polyglue::test {

class ExecutorAffinityTest {
   public:
#define CHECK(condition)                                                                 \
    do {                                                                                 \
        if (!(condition)) {                                                              \
            std::fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            std::abort();                                                                \
        }                                                                                \
    } while (0)

    struct Scheduler {
        std::thread::id thread = std::this_thread::get_id();
        int destroys = 0;
    };

    static uint8_t POLYGLUE_CALL isCurrent(void* cookie) {
        return static_cast<Scheduler*>(cookie)->thread == std::this_thread::get_id() ? 1 : 0;
    }

    static void POLYGLUE_CALL destroy(void* cookie) {
        ++static_cast<Scheduler*>(cookie)->destroys;
    }

    static abi::Executor executor(Scheduler& scheduler) {
        return abi::Executor{{abi::abiVersion, sizeof(abi::Executor)}, &scheduler, isCurrent, destroy};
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

    static void testInvalidExecutorsKeepCallerOwnership() {
        Scheduler owner;
        const auto ownerExecutor = executor(owner);
        auto invalid = executor(owner);
        abi::Token context{};
        abi::Token attachment{};
        CHECK(polyglue_context_open(nullptr, &context, nullptr) == Status::Ok);
        invalid.isCurrent = nullptr;
        CHECK(polyglue_context_attach(context, &invalid, abi::entryOwnerThread, &attachment, nullptr) == Status::InvalidDescriptor);
        invalid = executor(owner);
        invalid.header.abiVersion = abi::abiVersion + 1;
        CHECK(polyglue_context_attach(context, &invalid, abi::entryOwnerThread, &attachment, nullptr) == Status::IncompatibleAbi);
        CHECK(polyglue_context_attach(context, nullptr, abi::entryOwnerThread, &attachment, nullptr) == Status::InvalidDescriptor);
        CHECK(polyglue_context_attach(context, &ownerExecutor, abi::entryOwnerThread, &attachment, nullptr) == Status::Ok);

        CHECK(polyglue_context_close(context, nullptr) == Status::DrainPending);
        CHECK(polyglue_attachment_release(attachment, nullptr) == Status::Ok && owner.destroys == 1);
        CHECK(polyglue_context_release(context, nullptr) == Status::Ok);
    }
};

}  // namespace polyglue::test

using polyglue::test::ExecutorAffinityTest;

int main() {
    ExecutorAffinityTest::testWrongDomainSyncCallsFailBeforeEntry();
    ExecutorAffinityTest::testAnyThreadAttachmentsAdmitForeignThreads();
    ExecutorAffinityTest::testInvalidExecutorsKeepCallerOwnership();
}
