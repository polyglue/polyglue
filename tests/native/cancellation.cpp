#include <polyglue/async.h>
#include <polyglue/cancellation.h>

#include <array>
#include <barrier>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <thread>

#include "callback-gate.hpp"

#define CHECK(condition)                                                                 \
    do {                                                                                 \
        if (!(condition)) {                                                              \
            std::fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            std::abort();                                                                \
        }                                                                                \
    } while (0)

namespace {

struct Signal {
    polyglue::test::CallbackGate* gate = nullptr;
    unsigned calls = 0;
    unsigned destroys = 0;
};

void PG_CALL notify(void* data) {
    auto& signal = *static_cast<Signal*>(data);
    ++signal.calls;

    if (signal.gate != nullptr) {
        signal.gate->hold_callback();
    }
}

void PG_CALL destroy(void* data) {
    ++static_cast<Signal*>(data)->destroys;
}

pg_token subscribe(pg_token token, Signal& signal) {
    pg_notification notification{&signal, notify, destroy};
    pg_token observer{};
    CHECK(pg_cancel_token_subscribe(token, &notification, &observer) == PG_OK);
    CHECK(notification.data == nullptr);
    return observer;
}

bool requested(pg_token token) {
    std::uint8_t value = 0;
    CHECK(pg_cancel_token_requested(token, &value) == PG_OK);
    return value != 0;
}

void verify_authority() {
    pg_token context{};
    pg_token source{};
    pg_token token{};
    pg_token retained{};
    CHECK(pg_context_open(&context) == PG_OK);
    CHECK(pg_cancel_source_create(context, &source) == PG_OK);
    CHECK(pg_cancel_source_token(source, &token) == PG_OK);
    CHECK(pg_cancel_token_retain(token, &retained) == PG_OK);
    CHECK(pg_cancel_source_request(token) == PG_WRONG_HANDLE_KIND);
    CHECK(pg_cancel_token_release(source) == PG_WRONG_HANDLE_KIND);
    CHECK(pg_cancel_source_release(source) == PG_OK);
    CHECK(pg_cancel_source_request(source) == PG_STALE_HANDLE);
    CHECK(pg_cancel_token_release(token) == PG_OK);
    CHECK(!requested(retained));

    Signal signal;
    const auto observer = subscribe(retained, signal);
    CHECK(pg_context_close(context) == PG_DRAIN_PENDING);
    pg_notification late{&signal, notify, destroy};
    pg_token rejected{};
    CHECK(pg_cancel_token_subscribe(retained, &late, &rejected) == PG_CLOSED_CONTEXT && late.data == &signal);
    CHECK(pg_cancel_observer_release(observer) == PG_OK);
    CHECK(signal.calls == 0 && signal.destroys == 1);
    CHECK(!requested(retained));
    CHECK(pg_cancel_token_release(retained) == PG_OK);
    CHECK(pg_context_release(context) == PG_OK);
}

void verify_removal_race() {
    pg_token context{};
    pg_token source{};
    pg_token token{};
    CHECK(pg_context_open(&context) == PG_OK);
    CHECK(pg_cancel_source_create(context, &source) == PG_OK);
    CHECK(pg_cancel_source_token(source, &token) == PG_OK);
    polyglue::test::CallbackGate gate;
    Signal entered{&gate};
    Signal removed;
    Signal late;
    const auto active = subscribe(token, entered);
    const auto waiting = subscribe(token, removed);

    // clang-format off
    std::thread worker([&] {
        CHECK(pg_cancel_source_request(source) == PG_OK);
    });
    // clang-format on

    gate.wait_until_entered();
    CHECK(requested(token));
    CHECK(pg_cancel_source_request(source) == PG_OK);
    CHECK(pg_cancel_observer_release(active) == PG_DRAIN_PENDING);
    CHECK(entered.calls == 1 && entered.destroys == 0);
    CHECK(pg_cancel_observer_release(waiting) == PG_OK);
    CHECK(removed.calls == 0 && removed.destroys == 1);
    const auto completed = subscribe(token, late);
    CHECK(late.calls == 1 && late.destroys == 1);
    CHECK(pg_cancel_observer_release(completed) == PG_OK);
    CHECK(pg_cancel_source_release(source) == PG_OK);
    CHECK(pg_cancel_token_release(token) == PG_OK);
    CHECK(pg_context_close(context) == PG_DRAIN_PENDING);
    gate.allow_return();
    worker.join();
    CHECK(entered.calls == 1 && entered.destroys == 1);
    CHECK(pg_cancel_observer_release(active) == PG_OK);
    CHECK(pg_cancel_observer_release(active) == PG_STALE_HANDLE);
    CHECK(pg_context_release(context) == PG_OK);
}

void verify_registration_race() {
    for (unsigned iteration = 0; iteration < 32; ++iteration) {
        pg_token context{};
        pg_token source{};
        pg_token token{};
        CHECK(pg_context_open(&context) == PG_OK);
        CHECK(pg_cancel_source_create(context, &source) == PG_OK);
        CHECK(pg_cancel_source_token(source, &token) == PG_OK);
        std::barrier gate(2);
        Signal signal;

        // clang-format off
        std::thread worker([&] {
            gate.arrive_and_wait();
            CHECK(pg_cancel_source_request(source) == PG_OK);
        });
        // clang-format on

        gate.arrive_and_wait();
        const auto observer = subscribe(token, signal);
        worker.join();
        CHECK(signal.calls == 1 && signal.destroys == 1);
        CHECK(pg_cancel_observer_release(observer) == PG_OK);
        CHECK(pg_cancel_source_release(source) == PG_OK);
        CHECK(pg_cancel_token_release(token) == PG_OK);
        CHECK(pg_context_close(context) == PG_OK);
        CHECK(pg_context_release(context) == PG_OK);
    }
}

void PG_CALL preserve(void*) {}

pg_status PG_CALL enter(const pg_async_invocation* invocation) {
    *static_cast<pg_async_invocation*>(invocation->cookie) = *invocation;
    return PG_OK;
}

constexpr pg_contract_id contract{{79}};
constexpr pg_abi_header table{PG_ABI_VERSION, sizeof(pg_abi_header)};

pg_token prepare(pg_token context, pg_async_invocation& invocation) {
    const pg_provider_descriptor descriptor{{PG_ABI_VERSION, sizeof(pg_provider_descriptor)}, contract, &table, &invocation, preserve};
    pg_token provider{};
    CHECK(pg_provider_create(context, &descriptor, &provider) == PG_OK);
    pg_async_payload arguments{};
    pg_token prepared{};
    CHECK(pg_async_prepare(context, provider, contract, sizeof(table), contract, enter, &arguments, &prepared) == PG_OK);
    CHECK(pg_provider_release(provider) == PG_OK);
    return prepared;
}

void verify_shared_operations() {
    pg_token context{};
    pg_token source{};
    pg_token token{};
    CHECK(pg_context_open(&context) == PG_OK);
    CHECK(pg_cancel_source_create(context, &source) == PG_OK);
    CHECK(pg_cancel_source_token(source, &token) == PG_OK);
    polyglue::test::CallbackGate gate;
    Signal signal{&gate};
    const auto blocking_observer = subscribe(token, signal);

    std::array<pg_async_invocation, 4> calls{};
    std::array<pg_token, 4> operations{};

    for (std::size_t index = 0; index < operations.size(); ++index) {
        const auto prepared = prepare(context, calls[index]);
        const bool observing = index + 1 != operations.size();
        const auto status = observing ? pg_async_start_observing(prepared, token, &operations[index]) : pg_async_start(prepared, &operations[index]);
        CHECK(status == PG_OK);
        CHECK(pg_async_prepared_release(prepared) == PG_OK);
    }

    CHECK(pg_async_cancel(operations[0]) == PG_OK);
    CHECK(!requested(token));
    pg_async_payload empty{};
    CHECK(pg_async_complete(calls[1].completion, contract, PG_OK, &empty) == PG_OK);
    pg_async_delivery delivery{};
    CHECK(pg_async_delivery_claim(operations[1], contract, &delivery) == PG_OK);

    // clang-format off
    std::thread worker([&] {
        CHECK(pg_cancel_source_request(source) == PG_OK);
    });
    // clang-format on

    gate.wait_until_entered();
    CHECK(pg_async_delivery_commit(delivery.owner, PG_OK) == PG_CANCELLED);
    CHECK(pg_async_delivery_release(delivery.owner) == PG_OK);
    CHECK(pg_async_complete(calls[2].completion, contract, PG_OK, &empty) == PG_CANCELLED);
    CHECK(pg_async_complete(calls[3].completion, contract, PG_OK, &empty) == PG_OK);
    gate.allow_return();
    worker.join();

    for (std::size_t index = 0; index < operations.size(); ++index) {
        const bool cancelled = index + 1 != operations.size();
        std::uint8_t stopped = 0;
        CHECK(pg_async_execution_cancelled(calls[index].execution, &stopped) == PG_OK && stopped == cancelled);

        if (cancelled) {
            pg_status terminal = 0;
            CHECK(pg_async_observe(operations[index], &terminal) == PG_OK && terminal == PG_CANCELLED);
        }

        CHECK(pg_async_execution_end(calls[index].execution) == PG_OK);
        CHECK(pg_async_execution_release(calls[index].execution) == PG_OK);
        CHECK(pg_async_completion_release(calls[index].completion) == PG_OK);
        CHECK(pg_async_operation_release(operations[index]) == PG_OK);
    }

    pg_async_invocation untouched{};
    const auto prepared = prepare(context, untouched);
    pg_token rejected{};
    CHECK(pg_async_start_observing(prepared, token, &rejected) == PG_CANCELLED && rejected.ticket == 0 && untouched.execution.ticket == 0);
    CHECK(pg_async_start(prepared, &rejected) == PG_INVALID_STATE);
    CHECK(pg_async_prepared_release(prepared) == PG_OK);

    pg_token other_context{};
    pg_token other_source{};
    pg_token other_token{};
    CHECK(pg_context_open(&other_context) == PG_OK);
    CHECK(pg_cancel_source_create(other_context, &other_source) == PG_OK);
    CHECK(pg_cancel_source_token(other_source, &other_token) == PG_OK);
    const auto foreign = prepare(context, untouched);
    CHECK(pg_async_start_observing(foreign, other_token, &rejected) == PG_INVALID_ORIGIN && rejected.ticket == 0 && untouched.execution.ticket == 0);
    CHECK(pg_async_prepared_release(foreign) == PG_OK);
    CHECK(pg_cancel_token_release(other_token) == PG_OK);
    CHECK(pg_cancel_source_release(other_source) == PG_OK);
    CHECK(pg_context_close(other_context) == PG_OK);
    CHECK(pg_context_release(other_context) == PG_OK);

    CHECK(pg_cancel_observer_release(blocking_observer) == PG_OK);
    CHECK(pg_cancel_token_release(token) == PG_OK);
    CHECK(pg_cancel_source_release(source) == PG_OK);
    CHECK(pg_context_close(context) == PG_OK);
    CHECK(pg_context_release(context) == PG_OK);
}

}  // namespace

int main() {
    verify_authority();
    verify_removal_race();
    verify_registration_race();
    verify_shared_operations();
}
