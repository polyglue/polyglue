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

    static constexpr polyglue_abi_header table{POLYGLUE_ABI_VERSION, sizeof(polyglue_abi_header)};
    static constexpr polyglue_contract_id contract{{31}};
    static inline int destroys = 0;

    static void POLYGLUE_CALL destroy(void*) {
        ++destroys;
    }

    static polyglue_status bind(polyglue_token scope, polyglue_token* owner) {
        const polyglue_provider_descriptor descriptor{{POLYGLUE_ABI_VERSION, sizeof(polyglue_provider_descriptor)}, contract, &table, nullptr, destroy};
        return polyglue_provider_create(scope, &descriptor, owner);
    }

    static uint8_t POLYGLUE_CALL alwaysCurrent(void*) {
        return 1;
    }

    static polyglue_status POLYGLUE_CALL rejectTasks(void*, polyglue_task) {
        return POLYGLUE_SCHEDULER_REJECTED;
    }

    static constexpr polyglue_executor ownerExecutor{{POLYGLUE_ABI_VERSION, sizeof(polyglue_executor)}, nullptr, alwaysCurrent, rejectTasks, nullptr};

    static bool empty(polyglue_token token) {
        return token.origin[0] == 0 && token.origin[1] == 0 && token.context == 0 && token.ticket == 0;
    }

    static void testAttachmentCloseRevokesAdmissionAndDrainsResumably() {
        polyglue_token context{};
        polyglue_token attachment{};
        polyglue_token owner{};
        polyglue_token late{};
        polyglue_provider_call call{};
        polyglue_provider_call rejected{};
        CHECK(polyglue_context_open(nullptr, &context) == POLYGLUE_OK);
        CHECK(polyglue_context_attach(context, &ownerExecutor, &attachment) == POLYGLUE_OK && attachment.context == context.context);
        CHECK(polyglue_attachment_await_closed(attachment, 0) == POLYGLUE_INVALID_STATE);
        CHECK(bind(attachment, &owner) == POLYGLUE_OK);
        CHECK(polyglue_context_reference(attachment, &late) == POLYGLUE_OK && late.context == context.context);
        CHECK(polyglue_context_reference_release(late) == POLYGLUE_OK);
        late = {};
        CHECK(polyglue_provider_enter(owner, contract, sizeof(table), &call, nullptr) == POLYGLUE_OK);

        CHECK(polyglue_attachment_close(attachment) == POLYGLUE_DRAIN_PENDING);
        CHECK(polyglue_attachment_close(attachment) == POLYGLUE_DRAIN_PENDING);
        CHECK(polyglue_provider_enter(owner, contract, sizeof(table), &rejected, nullptr) == POLYGLUE_CLOSED_ATTACHMENT);
        CHECK(bind(attachment, &late) == POLYGLUE_CLOSED_ATTACHMENT && empty(late));
        CHECK(polyglue_context_reference(attachment, &late) == POLYGLUE_CLOSED_ATTACHMENT && empty(late));
        CHECK(polyglue_attachment_await_closed(attachment, 0) == POLYGLUE_DRAIN_PENDING);
        CHECK(polyglue_attachment_release(attachment) == POLYGLUE_DRAIN_PENDING);

        std::thread leaving([&call] { CHECK(polyglue_provider_leave(call.pin) == POLYGLUE_OK); });
        leaving.join();
        CHECK(polyglue_attachment_await_closed(attachment, 0) == POLYGLUE_DRAIN_PENDING);

        std::thread releasing([owner] { CHECK(polyglue_provider_release(owner) == POLYGLUE_OK); });
        CHECK(polyglue_attachment_await_closed(attachment, 60000) == POLYGLUE_OK);
        releasing.join();
        CHECK(destroys == 1);
        CHECK(polyglue_attachment_release(attachment) == POLYGLUE_OK);
        CHECK(polyglue_attachment_release(attachment) == POLYGLUE_STALE_HANDLE);
        CHECK(polyglue_context_close(context) == POLYGLUE_OK);
        CHECK(polyglue_context_release(context) == POLYGLUE_OK);
    }

    static void testContextShutdownClosesEveryAttachmentAndAwaitsTheirRelease() {
        polyglue_token context{};
        polyglue_token reference{};
        polyglue_token first{};
        polyglue_token second{};
        polyglue_token owner{};
        polyglue_token late{};
        CHECK(polyglue_context_open(nullptr, &context) == POLYGLUE_OK);
        CHECK(polyglue_context_reference(context, &reference) == POLYGLUE_OK);
        CHECK(polyglue_context_attach(context, &ownerExecutor, &first) == POLYGLUE_OK);
        CHECK(polyglue_context_attach(reference, &ownerExecutor, &second) == POLYGLUE_OK);
        CHECK(polyglue_context_await_closed(context, 0) == POLYGLUE_INVALID_STATE);
        CHECK(bind(second, &owner) == POLYGLUE_OK);

        CHECK(polyglue_context_close(context) == POLYGLUE_DRAIN_PENDING);
        CHECK(polyglue_context_attach(reference, &ownerExecutor, &late) == POLYGLUE_CLOSED_CONTEXT && empty(late));
        CHECK(bind(first, &late) == POLYGLUE_CLOSED_ATTACHMENT);
        CHECK(polyglue_attachment_close(first) == POLYGLUE_OK);
        CHECK(polyglue_attachment_release(first) == POLYGLUE_OK);
        CHECK(polyglue_context_await_closed(context, 0) == POLYGLUE_DRAIN_PENDING);
        CHECK(polyglue_provider_release(owner) == POLYGLUE_OK);
        CHECK(polyglue_attachment_release(second) == POLYGLUE_OK);
        CHECK(polyglue_context_await_closed(context, 0) == POLYGLUE_DRAIN_PENDING);
        CHECK(polyglue_context_reference_release(reference) == POLYGLUE_OK);
        CHECK(polyglue_context_await_closed(context, 0) == POLYGLUE_OK);
        CHECK(polyglue_context_release(context) == POLYGLUE_OK);
        CHECK(polyglue_context_attach(context, &ownerExecutor, &late) == POLYGLUE_STALE_HANDLE);
        CHECK(polyglue_attachment_close(context) == POLYGLUE_WRONG_HANDLE_KIND);
    }

    static void testEveryAttachAllocationFailureRollsBack() {
        polyglue_status attached = POLYGLUE_RESOURCE_EXHAUSTED;

        for (int failure = 0; attached == POLYGLUE_RESOURCE_EXHAUSTED; ++failure) {
            polyglue_token context{};
            polyglue_token attachment{};
            CHECK(polyglue_context_open(nullptr, &context) == POLYGLUE_OK);
            allocationsBeforeFailure = failure;
            attached = polyglue_context_attach(context, &ownerExecutor, &attachment);
            allocationsBeforeFailure = -1;

            if (attached == POLYGLUE_OK) {
                CHECK(polyglue_context_close(context) == POLYGLUE_DRAIN_PENDING);
                CHECK(polyglue_attachment_release(attachment) == POLYGLUE_OK);
            } else {
                CHECK(attached == POLYGLUE_RESOURCE_EXHAUSTED && empty(attachment));
            }

            CHECK(polyglue_context_close(context) == POLYGLUE_OK);
            CHECK(polyglue_context_release(context) == POLYGLUE_OK);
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
