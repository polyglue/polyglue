#include <polyglue/executor.h>

#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <string_view>
#include <thread>
#include <vector>

namespace {

thread_local int allocations_before_failure = -1;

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
    std::vector<pg_task> queued;
    bool accepting = true;
    int destroys = 0;
    pg_token other{};
};

int runs = 0;
int abandons = 0;

uint8_t PG_CALL is_current(void* cookie) {
    return static_cast<Scheduler*>(cookie)->thread == std::this_thread::get_id() ? 1 : 0;
}

pg_status PG_CALL submit(void* cookie, pg_task task) {
    auto& scheduler = *static_cast<Scheduler*>(cookie);

    if (!scheduler.accepting) {
        return PG_RESOURCE_EXHAUSTED;
    }

    scheduler.queued.push_back(task);
    return PG_OK;
}

void PG_CALL destroy(void* cookie) {
    auto& scheduler = *static_cast<Scheduler*>(cookie);
    uint8_t current = 0;
    const std::string_view owner = "owner";

    // The runtime destroys executors outside its lock, so a destroy callback may call back into it.
    if (scheduler.other.ticket != 0) {
        CHECK(pg_attachment_is_current(scheduler.other, pg_bytes_view{reinterpret_cast<const uint8_t*>(owner.data()), owner.size()}, &current) == PG_OK);
    }

    for (const auto task : scheduler.queued) {
        task.abandon(task.data);
    }

    scheduler.queued.clear();
    ++scheduler.destroys;
}

void PG_CALL run(void*) {
    ++runs;
}

void PG_CALL abandon(void*) {
    ++abandons;
}

pg_executor executor(Scheduler& scheduler) {
    return pg_executor{{PG_ABI_VERSION, sizeof(pg_executor)}, &scheduler, is_current, submit, destroy};
}

pg_bytes_view name(std::string_view text) {
    return pg_bytes_view{reinterpret_cast<const uint8_t*>(text.data()), text.size()};
}

constexpr pg_abi_header table{PG_ABI_VERSION, sizeof(pg_abi_header)};
constexpr pg_contract_id contract{{41}};

void PG_CALL destroy_provider(void*) {}

void test_wrong_domain_sync_calls_fail_before_entry() {
    Scheduler owner;
    const auto owner_executor = executor(owner);
    pg_token context{};
    pg_token attachment{};
    pg_token provider{};
    pg_provider_call call{};
    CHECK(pg_context_open(&context) == PG_OK);
    CHECK(pg_context_attach(context, &owner_executor, &attachment) == PG_OK);
    const pg_provider_descriptor descriptor{{PG_ABI_VERSION, sizeof(pg_provider_descriptor)}, contract, &table, nullptr, destroy_provider};
    CHECK(pg_provider_create(attachment, &descriptor, &provider) == PG_OK);

    std::thread foreign([provider] {
        pg_provider_call rejected{};
        CHECK(pg_provider_enter(provider, contract, sizeof(table), &rejected) == PG_WRONG_EXECUTOR && rejected.pin.ticket == 0);
    });
    foreign.join();

    CHECK(pg_provider_enter(provider, contract, sizeof(table), &call) == PG_OK);
    CHECK(pg_provider_leave(call.pin) == PG_OK);
    CHECK(pg_provider_release(provider) == PG_OK);
    CHECK(pg_context_close(context) == PG_DRAIN_PENDING);
    CHECK(pg_attachment_release(attachment) == PG_OK && owner.destroys == 1);
    CHECK(pg_context_release(context) == PG_OK);
}

void test_bindings_resolve_per_attachment_and_own_accepted_tasks() {
    Scheduler first_owner;
    Scheduler second_owner;
    Scheduler worker;
    Scheduler refusing;
    refusing.accepting = false;
    std::thread([&second_owner] { second_owner.thread = std::this_thread::get_id(); }).join();
    const auto first_executor = executor(first_owner);
    const auto second_executor = executor(second_owner);
    const auto worker_executor = executor(worker);
    const auto refusing_executor = executor(refusing);
    pg_token context{};
    pg_token first{};
    pg_token second{};
    uint8_t current = 9;
    CHECK(pg_context_open(&context) == PG_OK);
    CHECK(pg_context_attach(context, &first_executor, &first) == PG_OK);
    CHECK(pg_context_attach(context, &second_executor, &second) == PG_OK);
    worker.other = second;

    CHECK(pg_attachment_is_current(first, name("owner"), &current) == PG_OK && current == 1);
    CHECK(pg_attachment_is_current(second, name("owner"), &current) == PG_OK && current == 0);
    CHECK(pg_attachment_is_current(first, name("main"), &current) == PG_UNAVAILABLE_PLATFORM && current == 0);
    CHECK(pg_attachment_bind_executor(first, name("main"), &worker_executor) == PG_OK);
    CHECK(pg_attachment_is_current(first, name("main"), &current) == PG_OK && current == 1);
    CHECK(pg_attachment_is_current(second, name("main"), &current) == PG_UNAVAILABLE_PLATFORM);
    CHECK(pg_attachment_is_current(first, name("missing"), &current) == PG_INVALID_ARGUMENT);
    CHECK(pg_attachment_bind_executor(first, name("main"), &worker_executor) == PG_INVALID_STATE);
    CHECK(pg_attachment_bind_executor(first, name("owner"), &worker_executor) == PG_INVALID_STATE);
    CHECK(pg_attachment_bind_executor(first, name("Main"), &worker_executor) == PG_INVALID_ARGUMENT);
    CHECK(pg_attachment_bind_executor(first, name("9lives"), &worker_executor) == PG_INVALID_ARGUMENT);
    CHECK(pg_attachment_bind_executor(first, pg_bytes_view{nullptr, 4}, &worker_executor) == PG_INVALID_ARGUMENT);
    CHECK(pg_attachment_bind_executor(second, name("io-pool_2"), &refusing_executor) == PG_OK);

    const pg_task task{nullptr, run, abandon};
    CHECK(pg_attachment_submit(first, name("main"), task) == PG_OK && worker.queued.size() == 1);
    CHECK(pg_attachment_submit(first, name("main"), task) == PG_OK && worker.queued.size() == 2);
    worker.queued.front().run(worker.queued.front().data);
    worker.queued.erase(worker.queued.begin());
    CHECK(pg_attachment_submit(second, name("io-pool_2"), task) == PG_SCHEDULER_REJECTED);
    task.abandon(task.data);
    CHECK(pg_attachment_submit(first, name("main"), pg_task{nullptr, nullptr, abandon}) == PG_INVALID_ARGUMENT);

    CHECK(pg_attachment_close(first) == PG_OK);
    CHECK(pg_attachment_submit(first, name("main"), task) == PG_CLOSED_ATTACHMENT);
    CHECK(pg_attachment_bind_executor(first, name("late"), &worker_executor) == PG_CLOSED_ATTACHMENT);
    CHECK(pg_attachment_release(first) == PG_OK);
    CHECK(first_owner.destroys == 1 && worker.destroys == 1);
    CHECK(runs == 1 && abandons == 2);

    CHECK(pg_context_close(context) == PG_DRAIN_PENDING);
    CHECK(pg_attachment_release(second) == PG_OK && second_owner.destroys == 1 && refusing.destroys == 1);
    CHECK(pg_context_release(context) == PG_OK);
}

void test_invalid_executors_and_failed_binds_keep_caller_ownership() {
    Scheduler owner;
    Scheduler named;
    const auto owner_executor = executor(owner);
    auto invalid = executor(owner);
    pg_token context{};
    pg_token attachment{};
    CHECK(pg_context_open(&context) == PG_OK);
    invalid.submit = nullptr;
    CHECK(pg_context_attach(context, &invalid, &attachment) == PG_INVALID_DESCRIPTOR);
    invalid = executor(owner);
    invalid.header.abi_version = PG_ABI_VERSION + 1;
    CHECK(pg_context_attach(context, &invalid, &attachment) == PG_INCOMPATIBLE_ABI);
    CHECK(pg_context_attach(context, nullptr, &attachment) == PG_INVALID_DESCRIPTOR);
    CHECK(pg_context_attach(context, &owner_executor, &attachment) == PG_OK);

    const auto named_executor = executor(named);
    pg_status bound = PG_RESOURCE_EXHAUSTED;

    for (int failure = 0; bound == PG_RESOURCE_EXHAUSTED; ++failure) {
        allocations_before_failure = failure;
        bound = pg_attachment_bind_executor(attachment, name("background-renderer-pool"), &named_executor);
        allocations_before_failure = -1;
        CHECK(bound == PG_OK || named.destroys == 0);
    }

    CHECK(bound == PG_OK);
    CHECK(pg_context_close(context) == PG_DRAIN_PENDING);
    CHECK(pg_attachment_release(attachment) == PG_OK && owner.destroys == 1 && named.destroys == 1);
    CHECK(pg_context_release(context) == PG_OK);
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
    test_wrong_domain_sync_calls_fail_before_entry();
    test_bindings_resolve_per_attachment_and_own_accepted_tasks();
    test_invalid_executors_and_failed_binds_keep_caller_ownership();
}
