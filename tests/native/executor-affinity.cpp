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
    std::vector<polyglue_task> queued;
    bool accepting = true;
    int destroys = 0;
    polyglue_token other{};
};

int runs = 0;
int abandons = 0;

uint8_t POLYGLUE_CALL is_current(void* cookie) {
    return static_cast<Scheduler*>(cookie)->thread == std::this_thread::get_id() ? 1 : 0;
}

polyglue_status POLYGLUE_CALL submit(void* cookie, polyglue_task task) {
    auto& scheduler = *static_cast<Scheduler*>(cookie);

    if (!scheduler.accepting) {
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }

    scheduler.queued.push_back(task);
    return POLYGLUE_OK;
}

void POLYGLUE_CALL destroy(void* cookie) {
    auto& scheduler = *static_cast<Scheduler*>(cookie);
    uint8_t current = 0;
    const std::string_view owner = "owner";

    // The runtime destroys executors outside its lock, so a destroy callback may call back into it.
    if (scheduler.other.ticket != 0) {
        CHECK(polyglue_attachment_is_current(scheduler.other, polyglue_bytes_view{reinterpret_cast<const uint8_t*>(owner.data()), owner.size()}, &current) == POLYGLUE_OK);
    }

    for (const auto task : scheduler.queued) {
        task.abandon(task.data);
    }

    scheduler.queued.clear();
    ++scheduler.destroys;
}

void POLYGLUE_CALL run(void*) {
    ++runs;
}

void POLYGLUE_CALL abandon(void*) {
    ++abandons;
}

polyglue_executor executor(Scheduler& scheduler) {
    return polyglue_executor{{POLYGLUE_ABI_VERSION, sizeof(polyglue_executor)}, &scheduler, is_current, submit, destroy};
}

polyglue_bytes_view name(std::string_view text) {
    return polyglue_bytes_view{reinterpret_cast<const uint8_t*>(text.data()), text.size()};
}

constexpr polyglue_abi_header table{POLYGLUE_ABI_VERSION, sizeof(polyglue_abi_header)};
constexpr polyglue_contract_id contract{{41}};

void POLYGLUE_CALL destroy_provider(void*) {}

void test_wrong_domain_sync_calls_fail_before_entry() {
    Scheduler owner;
    const auto owner_executor = executor(owner);
    polyglue_token context{};
    polyglue_token attachment{};
    polyglue_token provider{};
    polyglue_provider_call call{};
    CHECK(polyglue_context_open(&context) == POLYGLUE_OK);
    CHECK(polyglue_context_attach(context, &owner_executor, &attachment) == POLYGLUE_OK);
    const polyglue_provider_descriptor descriptor{{POLYGLUE_ABI_VERSION, sizeof(polyglue_provider_descriptor)}, contract, &table, nullptr, destroy_provider};
    CHECK(polyglue_provider_create(attachment, &descriptor, &provider) == POLYGLUE_OK);

    std::thread foreign([provider] {
        polyglue_provider_call rejected{};
        CHECK(polyglue_provider_enter(provider, contract, sizeof(table), &rejected) == POLYGLUE_WRONG_EXECUTOR && rejected.pin.ticket == 0);
    });
    foreign.join();

    CHECK(polyglue_provider_enter(provider, contract, sizeof(table), &call) == POLYGLUE_OK);
    CHECK(polyglue_provider_leave(call.pin) == POLYGLUE_OK);
    CHECK(polyglue_provider_release(provider) == POLYGLUE_OK);
    CHECK(polyglue_context_close(context) == POLYGLUE_DRAIN_PENDING);
    CHECK(polyglue_attachment_release(attachment) == POLYGLUE_OK && owner.destroys == 1);
    CHECK(polyglue_context_release(context) == POLYGLUE_OK);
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
    polyglue_token context{};
    polyglue_token first{};
    polyglue_token second{};
    uint8_t current = 9;
    CHECK(polyglue_context_open(&context) == POLYGLUE_OK);
    CHECK(polyglue_context_attach(context, &first_executor, &first) == POLYGLUE_OK);
    CHECK(polyglue_context_attach(context, &second_executor, &second) == POLYGLUE_OK);
    worker.other = second;

    CHECK(polyglue_attachment_is_current(first, name("owner"), &current) == POLYGLUE_OK && current == 1);
    CHECK(polyglue_attachment_is_current(second, name("owner"), &current) == POLYGLUE_OK && current == 0);
    CHECK(polyglue_attachment_is_current(first, name("main"), &current) == POLYGLUE_UNAVAILABLE_PLATFORM && current == 0);
    CHECK(polyglue_attachment_bind_executor(first, name("main"), &worker_executor) == POLYGLUE_OK);
    CHECK(polyglue_attachment_is_current(first, name("main"), &current) == POLYGLUE_OK && current == 1);
    CHECK(polyglue_attachment_is_current(second, name("main"), &current) == POLYGLUE_UNAVAILABLE_PLATFORM);
    CHECK(polyglue_attachment_is_current(first, name("missing"), &current) == POLYGLUE_INVALID_ARGUMENT);
    CHECK(polyglue_attachment_bind_executor(first, name("main"), &worker_executor) == POLYGLUE_INVALID_STATE);
    CHECK(polyglue_attachment_bind_executor(first, name("owner"), &worker_executor) == POLYGLUE_INVALID_STATE);
    CHECK(polyglue_attachment_bind_executor(first, name("Main"), &worker_executor) == POLYGLUE_INVALID_ARGUMENT);
    CHECK(polyglue_attachment_bind_executor(first, name("9lives"), &worker_executor) == POLYGLUE_INVALID_ARGUMENT);
    CHECK(polyglue_attachment_bind_executor(first, polyglue_bytes_view{nullptr, 4}, &worker_executor) == POLYGLUE_INVALID_ARGUMENT);
    CHECK(polyglue_attachment_bind_executor(second, name("io-pool_2"), &refusing_executor) == POLYGLUE_OK);

    const polyglue_task task{nullptr, run, abandon};
    CHECK(polyglue_attachment_submit(first, name("main"), task) == POLYGLUE_OK && worker.queued.size() == 1);
    CHECK(polyglue_attachment_submit(first, name("main"), task) == POLYGLUE_OK && worker.queued.size() == 2);
    worker.queued.front().run(worker.queued.front().data);
    worker.queued.erase(worker.queued.begin());
    CHECK(polyglue_attachment_submit(second, name("io-pool_2"), task) == POLYGLUE_SCHEDULER_REJECTED);
    task.abandon(task.data);
    CHECK(polyglue_attachment_submit(first, name("main"), polyglue_task{nullptr, nullptr, abandon}) == POLYGLUE_INVALID_ARGUMENT);

    CHECK(polyglue_attachment_close(first) == POLYGLUE_OK);
    CHECK(polyglue_attachment_submit(first, name("main"), task) == POLYGLUE_CLOSED_ATTACHMENT);
    CHECK(polyglue_attachment_bind_executor(first, name("late"), &worker_executor) == POLYGLUE_CLOSED_ATTACHMENT);
    CHECK(polyglue_attachment_release(first) == POLYGLUE_OK);
    CHECK(first_owner.destroys == 1 && worker.destroys == 1);
    CHECK(runs == 1 && abandons == 2);

    CHECK(polyglue_context_close(context) == POLYGLUE_DRAIN_PENDING);
    CHECK(polyglue_attachment_release(second) == POLYGLUE_OK && second_owner.destroys == 1 && refusing.destroys == 1);
    CHECK(polyglue_context_release(context) == POLYGLUE_OK);
}

void test_invalid_executors_and_failed_binds_keep_caller_ownership() {
    Scheduler owner;
    Scheduler named;
    const auto owner_executor = executor(owner);
    auto invalid = executor(owner);
    polyglue_token context{};
    polyglue_token attachment{};
    CHECK(polyglue_context_open(&context) == POLYGLUE_OK);
    invalid.submit = nullptr;
    CHECK(polyglue_context_attach(context, &invalid, &attachment) == POLYGLUE_INVALID_DESCRIPTOR);
    invalid = executor(owner);
    invalid.header.abi_version = POLYGLUE_ABI_VERSION + 1;
    CHECK(polyglue_context_attach(context, &invalid, &attachment) == POLYGLUE_INCOMPATIBLE_ABI);
    CHECK(polyglue_context_attach(context, nullptr, &attachment) == POLYGLUE_INVALID_DESCRIPTOR);
    CHECK(polyglue_context_attach(context, &owner_executor, &attachment) == POLYGLUE_OK);

    const auto named_executor = executor(named);
    polyglue_status bound = POLYGLUE_RESOURCE_EXHAUSTED;

    for (int failure = 0; bound == POLYGLUE_RESOURCE_EXHAUSTED; ++failure) {
        allocations_before_failure = failure;
        bound = polyglue_attachment_bind_executor(attachment, name("background-renderer-pool"), &named_executor);
        allocations_before_failure = -1;
        CHECK(bound == POLYGLUE_OK || named.destroys == 0);
    }

    CHECK(bound == POLYGLUE_OK);
    CHECK(polyglue_context_close(context) == POLYGLUE_DRAIN_PENDING);
    CHECK(polyglue_attachment_release(attachment) == POLYGLUE_OK && owner.destroys == 1 && named.destroys == 1);
    CHECK(polyglue_context_release(context) == POLYGLUE_OK);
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
