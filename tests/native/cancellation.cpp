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

namespace polyglue::test {

class CancellationTest {
   public:
    struct Signal {
        polyglue::test::CallbackGate* gate = nullptr;
        unsigned calls = 0;
        unsigned destroys = 0;
    };

    static void POLYGLUE_CALL notify(void* data) {
        auto& signal = *static_cast<Signal*>(data);
        ++signal.calls;

        if (signal.gate != nullptr) {
            signal.gate->holdCallback();
        }
    }

    static void POLYGLUE_CALL destroy(void* data) {
        ++static_cast<Signal*>(data)->destroys;
    }

    static polyglue_token subscribe(polyglue_token token, Signal& signal) {
        polyglue_notification notification{&signal, notify, destroy};
        polyglue_token observer{};
        CHECK(polyglue_cancel_token_subscribe(token, &notification, &observer) == POLYGLUE_OK);
        CHECK(notification.data == nullptr);
        return observer;
    }

    static bool requested(polyglue_token token) {
        std::uint8_t value = 0;
        CHECK(polyglue_cancel_token_requested(token, &value) == POLYGLUE_OK);
        return value != 0;
    }

    static void verifyAuthority() {
        polyglue_token context{};
        polyglue_token source{};
        polyglue_token token{};
        polyglue_token retained{};
        CHECK(polyglue_context_open(nullptr, &context) == POLYGLUE_OK);
        CHECK(polyglue_cancel_source_create(context, &source) == POLYGLUE_OK);
        CHECK(polyglue_cancel_source_token(source, &token) == POLYGLUE_OK);
        CHECK(polyglue_cancel_token_retain(token, &retained) == POLYGLUE_OK);
        CHECK(polyglue_cancel_source_request(token) == POLYGLUE_WRONG_HANDLE_KIND);
        CHECK(polyglue_cancel_token_release(source) == POLYGLUE_WRONG_HANDLE_KIND);
        CHECK(polyglue_cancel_source_release(source) == POLYGLUE_OK);
        CHECK(polyglue_cancel_source_request(source) == POLYGLUE_STALE_HANDLE);
        CHECK(polyglue_cancel_token_release(token) == POLYGLUE_OK);
        CHECK(!requested(retained));

        Signal signal;
        const auto observer = subscribe(retained, signal);
        CHECK(polyglue_context_close(context) == POLYGLUE_DRAIN_PENDING);
        polyglue_notification late{&signal, notify, destroy};
        polyglue_token rejected{};
        CHECK(polyglue_cancel_token_subscribe(retained, &late, &rejected) == POLYGLUE_CLOSED_CONTEXT && late.data == &signal);
        CHECK(polyglue_cancel_observer_release(observer) == POLYGLUE_OK);
        CHECK(signal.calls == 0 && signal.destroys == 1);
        CHECK(!requested(retained));
        CHECK(polyglue_cancel_token_release(retained) == POLYGLUE_OK);
        CHECK(polyglue_context_release(context) == POLYGLUE_OK);
    }

    static void verifyRemovalRace() {
        polyglue_token context{};
        polyglue_token source{};
        polyglue_token token{};
        CHECK(polyglue_context_open(nullptr, &context) == POLYGLUE_OK);
        CHECK(polyglue_cancel_source_create(context, &source) == POLYGLUE_OK);
        CHECK(polyglue_cancel_source_token(source, &token) == POLYGLUE_OK);
        polyglue::test::CallbackGate gate;
        Signal entered{&gate};
        Signal removed;
        Signal late;
        const auto active = subscribe(token, entered);
        const auto waiting = subscribe(token, removed);

        // clang-format off
        std::thread worker([&] {
            CHECK(polyglue_cancel_source_request(source) == POLYGLUE_OK);
        });
        // clang-format on

        gate.waitUntilEntered();
        CHECK(requested(token));
        CHECK(polyglue_cancel_source_request(source) == POLYGLUE_OK);
        CHECK(polyglue_cancel_observer_release(active) == POLYGLUE_DRAIN_PENDING);
        CHECK(entered.calls == 1 && entered.destroys == 0);
        CHECK(polyglue_cancel_observer_release(waiting) == POLYGLUE_OK);
        CHECK(removed.calls == 0 && removed.destroys == 1);
        const auto completed = subscribe(token, late);
        CHECK(late.calls == 1 && late.destroys == 1);
        CHECK(polyglue_cancel_observer_release(completed) == POLYGLUE_OK);
        CHECK(polyglue_cancel_source_release(source) == POLYGLUE_OK);
        CHECK(polyglue_cancel_token_release(token) == POLYGLUE_OK);
        CHECK(polyglue_context_close(context) == POLYGLUE_DRAIN_PENDING);
        gate.allowReturn();
        worker.join();
        CHECK(entered.calls == 1 && entered.destroys == 1);
        CHECK(polyglue_cancel_observer_release(active) == POLYGLUE_OK);
        CHECK(polyglue_cancel_observer_release(active) == POLYGLUE_STALE_HANDLE);
        CHECK(polyglue_context_release(context) == POLYGLUE_OK);
    }

    static void verifyRegistrationRace() {
        for (unsigned iteration = 0; iteration < 32; ++iteration) {
            polyglue_token context{};
            polyglue_token source{};
            polyglue_token token{};
            CHECK(polyglue_context_open(nullptr, &context) == POLYGLUE_OK);
            CHECK(polyglue_cancel_source_create(context, &source) == POLYGLUE_OK);
            CHECK(polyglue_cancel_source_token(source, &token) == POLYGLUE_OK);
            std::barrier gate(2);
            Signal signal;

            // clang-format off
            std::thread worker([&] {
                gate.arrive_and_wait();
                CHECK(polyglue_cancel_source_request(source) == POLYGLUE_OK);
            });
            // clang-format on

            gate.arrive_and_wait();
            const auto observer = subscribe(token, signal);
            worker.join();
            CHECK(signal.calls == 1 && signal.destroys == 1);
            CHECK(polyglue_cancel_observer_release(observer) == POLYGLUE_OK);
            CHECK(polyglue_cancel_source_release(source) == POLYGLUE_OK);
            CHECK(polyglue_cancel_token_release(token) == POLYGLUE_OK);
            CHECK(polyglue_context_close(context) == POLYGLUE_OK);
            CHECK(polyglue_context_release(context) == POLYGLUE_OK);
        }
    }

    static void POLYGLUE_CALL preserve(void*) {}

    static polyglue_status POLYGLUE_CALL enter(const polyglue_async_invocation* invocation) {
        *static_cast<polyglue_async_invocation*>(invocation->cookie) = *invocation;
        return POLYGLUE_OK;
    }

    static constexpr polyglue_contract_id contract{{79}};
    static constexpr polyglue_abi_header table{POLYGLUE_ABI_VERSION, sizeof(polyglue_abi_header)};

    static polyglue_token prepare(polyglue_token context, polyglue_async_invocation& invocation) {
        const polyglue_provider_descriptor descriptor{{POLYGLUE_ABI_VERSION, sizeof(polyglue_provider_descriptor)}, contract, &table, &invocation, preserve};
        polyglue_token provider{};
        CHECK(polyglue_provider_create(context, &descriptor, &provider) == POLYGLUE_OK);
        polyglue_async_payload arguments{};
        polyglue_token prepared{};
        CHECK(polyglue_async_prepare(context, provider, contract, sizeof(table), contract, enter, &arguments, &prepared) == POLYGLUE_OK);
        CHECK(polyglue_provider_release(provider) == POLYGLUE_OK);
        return prepared;
    }

    static void verifySharedOperations() {
        polyglue_token context{};
        polyglue_token source{};
        polyglue_token token{};
        CHECK(polyglue_context_open(nullptr, &context) == POLYGLUE_OK);
        CHECK(polyglue_cancel_source_create(context, &source) == POLYGLUE_OK);
        CHECK(polyglue_cancel_source_token(source, &token) == POLYGLUE_OK);
        polyglue::test::CallbackGate gate;
        Signal signal{&gate};
        const auto blockingObserver = subscribe(token, signal);

        std::array<polyglue_async_invocation, 4> calls{};
        std::array<polyglue_token, 4> operations{};

        for (std::size_t index = 0; index < operations.size(); ++index) {
            const auto prepared = prepare(context, calls[index]);
            const bool observing = index + 1 != operations.size();
            const auto status = observing ? polyglue_async_start_observing(prepared, token, &operations[index]) : polyglue_async_start(prepared, &operations[index]);
            CHECK(status == POLYGLUE_OK);
            CHECK(polyglue_async_prepared_release(prepared) == POLYGLUE_OK);
        }

        CHECK(polyglue_async_cancel(operations[0]) == POLYGLUE_OK);
        CHECK(!requested(token));
        polyglue_async_payload empty{};
        CHECK(polyglue_async_complete(calls[1].completion, contract, POLYGLUE_OK, &empty) == POLYGLUE_OK);
        polyglue_async_delivery delivery{};
        CHECK(polyglue_async_delivery_claim(operations[1], contract, &delivery) == POLYGLUE_OK);

        // clang-format off
        std::thread worker([&] {
            CHECK(polyglue_cancel_source_request(source) == POLYGLUE_OK);
        });
        // clang-format on

        gate.waitUntilEntered();
        CHECK(polyglue_async_delivery_commit(delivery.owner, POLYGLUE_OK) == POLYGLUE_CANCELLED);
        CHECK(polyglue_async_delivery_release(delivery.owner) == POLYGLUE_OK);
        CHECK(polyglue_async_complete(calls[2].completion, contract, POLYGLUE_OK, &empty) == POLYGLUE_CANCELLED);
        CHECK(polyglue_async_complete(calls[3].completion, contract, POLYGLUE_OK, &empty) == POLYGLUE_OK);
        gate.allowReturn();
        worker.join();

        for (std::size_t index = 0; index < operations.size(); ++index) {
            const bool cancelled = index + 1 != operations.size();
            std::uint8_t stopped = 0;
            CHECK(polyglue_async_execution_cancelled(calls[index].execution, &stopped) == POLYGLUE_OK && stopped == cancelled);

            if (cancelled) {
                polyglue_status terminal = 0;
                CHECK(polyglue_async_observe(operations[index], &terminal) == POLYGLUE_OK && terminal == POLYGLUE_CANCELLED);
            }

            CHECK(polyglue_async_execution_end(calls[index].execution) == POLYGLUE_OK);
            CHECK(polyglue_async_execution_release(calls[index].execution) == POLYGLUE_OK);
            CHECK(polyglue_async_completion_release(calls[index].completion) == POLYGLUE_OK);
            CHECK(polyglue_async_operation_release(operations[index]) == POLYGLUE_OK);
        }

        polyglue_async_invocation untouched{};
        const auto prepared = prepare(context, untouched);
        polyglue_token rejected{};
        CHECK(polyglue_async_start_observing(prepared, token, &rejected) == POLYGLUE_CANCELLED && rejected.ticket == 0 && untouched.execution.ticket == 0);
        CHECK(polyglue_async_start(prepared, &rejected) == POLYGLUE_INVALID_STATE);
        CHECK(polyglue_async_prepared_release(prepared) == POLYGLUE_OK);

        polyglue_token otherContext{};
        polyglue_token otherSource{};
        polyglue_token otherToken{};
        CHECK(polyglue_context_open(nullptr, &otherContext) == POLYGLUE_OK);
        CHECK(polyglue_cancel_source_create(otherContext, &otherSource) == POLYGLUE_OK);
        CHECK(polyglue_cancel_source_token(otherSource, &otherToken) == POLYGLUE_OK);
        const auto foreign = prepare(context, untouched);
        CHECK(polyglue_async_start_observing(foreign, otherToken, &rejected) == POLYGLUE_INVALID_ORIGIN && rejected.ticket == 0 && untouched.execution.ticket == 0);
        CHECK(polyglue_async_prepared_release(foreign) == POLYGLUE_OK);
        CHECK(polyglue_cancel_token_release(otherToken) == POLYGLUE_OK);
        CHECK(polyglue_cancel_source_release(otherSource) == POLYGLUE_OK);
        CHECK(polyglue_context_close(otherContext) == POLYGLUE_OK);
        CHECK(polyglue_context_release(otherContext) == POLYGLUE_OK);

        CHECK(polyglue_cancel_observer_release(blockingObserver) == POLYGLUE_OK);
        CHECK(polyglue_cancel_token_release(token) == POLYGLUE_OK);
        CHECK(polyglue_cancel_source_release(source) == POLYGLUE_OK);
        CHECK(polyglue_context_close(context) == POLYGLUE_OK);
        CHECK(polyglue_context_release(context) == POLYGLUE_OK);
    }
};

}  // namespace polyglue::test

using polyglue::test::CancellationTest;

int main() {
    CancellationTest::verifyAuthority();
    CancellationTest::verifyRemovalRace();
    CancellationTest::verifyRegistrationRace();
    CancellationTest::verifySharedOperations();
}
