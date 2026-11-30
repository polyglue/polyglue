#include <polyglue/executor.h>

#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <thread>

namespace {

thread_local int allocations_before_failure = -1;

#define CHECK(condition)                                                                 \
    do {                                                                                 \
        if (!(condition)) {                                                              \
            std::fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            std::abort();                                                                \
        }                                                                                \
    } while (0)

constexpr pg_abi_header table{PG_ABI_VERSION, sizeof(pg_abi_header)};
constexpr pg_contract_id contract{{31}};
int destroys = 0;

void PG_CALL destroy(void*) {
    ++destroys;
}

pg_status bind(pg_token scope, pg_token* owner) {
    const pg_provider_descriptor descriptor{{PG_ABI_VERSION, sizeof(pg_provider_descriptor)}, contract, &table, nullptr, destroy};
    return pg_provider_create(scope, &descriptor, owner);
}

uint8_t PG_CALL always_current(void*) {
    return 1;
}

pg_status PG_CALL reject_tasks(void*, pg_task) {
    return PG_SCHEDULER_REJECTED;
}

constexpr pg_executor owner_executor{{PG_ABI_VERSION, sizeof(pg_executor)}, nullptr, always_current, reject_tasks, nullptr};

bool empty(pg_token token) {
    return token.origin[0] == 0 && token.origin[1] == 0 && token.context == 0 && token.ticket == 0;
}

void test_attachment_close_revokes_admission_and_drains_resumably() {
    pg_token context{};
    pg_token attachment{};
    pg_token owner{};
    pg_token late{};
    pg_provider_call call{};
    pg_provider_call rejected{};
    CHECK(pg_context_open(&context) == PG_OK);
    CHECK(pg_context_attach(context, &owner_executor, &attachment) == PG_OK && attachment.context == context.context);
    CHECK(pg_attachment_await_closed(attachment, 0) == PG_INVALID_STATE);
    CHECK(bind(attachment, &owner) == PG_OK);
    CHECK(pg_context_reference(attachment, &late) == PG_OK && late.context == context.context);
    CHECK(pg_context_reference_release(late) == PG_OK);
    late = {};
    CHECK(pg_provider_enter(owner, contract, sizeof(table), &call) == PG_OK);

    CHECK(pg_attachment_close(attachment) == PG_DRAIN_PENDING);
    CHECK(pg_attachment_close(attachment) == PG_DRAIN_PENDING);
    CHECK(pg_provider_enter(owner, contract, sizeof(table), &rejected) == PG_CLOSED_ATTACHMENT);
    CHECK(bind(attachment, &late) == PG_CLOSED_ATTACHMENT && empty(late));
    CHECK(pg_context_reference(attachment, &late) == PG_CLOSED_ATTACHMENT && empty(late));
    CHECK(pg_attachment_await_closed(attachment, 0) == PG_DRAIN_PENDING);
    CHECK(pg_attachment_release(attachment) == PG_DRAIN_PENDING);

    std::thread leaving([&call] { CHECK(pg_provider_leave(call.pin) == PG_OK); });
    leaving.join();
    CHECK(pg_attachment_await_closed(attachment, 0) == PG_DRAIN_PENDING);

    std::thread releasing([owner] { CHECK(pg_provider_release(owner) == PG_OK); });
    CHECK(pg_attachment_await_closed(attachment, 60000) == PG_OK);
    releasing.join();
    CHECK(destroys == 1);
    CHECK(pg_attachment_release(attachment) == PG_OK);
    CHECK(pg_attachment_release(attachment) == PG_STALE_HANDLE);
    CHECK(pg_context_close(context) == PG_OK);
    CHECK(pg_context_release(context) == PG_OK);
}

void test_context_shutdown_closes_every_attachment_and_awaits_their_release() {
    pg_token context{};
    pg_token reference{};
    pg_token first{};
    pg_token second{};
    pg_token owner{};
    pg_token late{};
    CHECK(pg_context_open(&context) == PG_OK);
    CHECK(pg_context_reference(context, &reference) == PG_OK);
    CHECK(pg_context_attach(context, &owner_executor, &first) == PG_OK);
    CHECK(pg_context_attach(reference, &owner_executor, &second) == PG_OK);
    CHECK(pg_context_await_closed(context, 0) == PG_INVALID_STATE);
    CHECK(bind(second, &owner) == PG_OK);

    CHECK(pg_context_close(context) == PG_DRAIN_PENDING);
    CHECK(pg_context_attach(reference, &owner_executor, &late) == PG_CLOSED_CONTEXT && empty(late));
    CHECK(bind(first, &late) == PG_CLOSED_ATTACHMENT);
    CHECK(pg_attachment_close(first) == PG_OK);
    CHECK(pg_attachment_release(first) == PG_OK);
    CHECK(pg_context_await_closed(context, 0) == PG_DRAIN_PENDING);
    CHECK(pg_provider_release(owner) == PG_OK);
    CHECK(pg_attachment_release(second) == PG_OK);
    CHECK(pg_context_await_closed(context, 0) == PG_DRAIN_PENDING);
    CHECK(pg_context_reference_release(reference) == PG_OK);
    CHECK(pg_context_await_closed(context, 0) == PG_OK);
    CHECK(pg_context_release(context) == PG_OK);
    CHECK(pg_context_attach(context, &owner_executor, &late) == PG_STALE_HANDLE);
    CHECK(pg_attachment_close(context) == PG_WRONG_HANDLE_KIND);
}

void test_every_attach_allocation_failure_rolls_back() {
    pg_status attached = PG_RESOURCE_EXHAUSTED;

    for (int failure = 0; attached == PG_RESOURCE_EXHAUSTED; ++failure) {
        pg_token context{};
        pg_token attachment{};
        CHECK(pg_context_open(&context) == PG_OK);
        allocations_before_failure = failure;
        attached = pg_context_attach(context, &owner_executor, &attachment);
        allocations_before_failure = -1;

        if (attached == PG_OK) {
            CHECK(pg_context_close(context) == PG_DRAIN_PENDING);
            CHECK(pg_attachment_release(attachment) == PG_OK);
        } else {
            CHECK(attached == PG_RESOURCE_EXHAUSTED && empty(attachment));
        }

        CHECK(pg_context_close(context) == PG_OK);
        CHECK(pg_context_release(context) == PG_OK);
    }
}

}  // namespace

void* operator new(std::size_t size) {
    if (allocations_before_failure == 0) {
        throw std::bad_alloc();
    }

    if (allocations_before_failure > 0) {
        --allocations_before_failure;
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
    test_attachment_close_revokes_admission_and_drains_resumably();
    test_context_shutdown_closes_every_attachment_and_awaits_their_release();
    test_every_attach_allocation_failure_rolls_back();
}
