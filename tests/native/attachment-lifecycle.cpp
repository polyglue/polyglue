#include <polyglue/executor.h>

#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <thread>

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
    static inline int destroys = 0;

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
    AttachmentLifecycleTest::testEveryAttachAllocationFailureRollsBack();
}
