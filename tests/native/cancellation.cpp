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

    static abi::Token subscribe(abi::Token token, Signal& signal) {
        abi::Notification notification{&signal, notify, destroy};
        abi::Token observer{};
        CHECK(polyglue_cancel_token_subscribe(token, &notification, &observer) == Status::Ok);
        CHECK(notification.data == nullptr);
        return observer;
    }

    static bool requested(abi::Token token) {
        std::uint8_t value = 0;
        CHECK(polyglue_cancel_token_requested(token, &value) == Status::Ok);
        return value != 0;
    }

    static void verifyAuthority() {
        abi::Token context{};
        abi::Token source{};
        abi::Token token{};
        abi::Token retained{};
        CHECK(polyglue_context_open(nullptr, &context) == Status::Ok);
        CHECK(polyglue_cancel_source_create(context, &source) == Status::Ok);
        CHECK(polyglue_cancel_source_token(source, &token) == Status::Ok);
        CHECK(polyglue_cancel_token_retain(token, &retained) == Status::Ok);
        CHECK(polyglue_cancel_source_request(token) == Status::WrongHandleKind);
        CHECK(polyglue_cancel_token_release(source) == Status::WrongHandleKind);
        CHECK(polyglue_cancel_source_release(source) == Status::Ok);
        CHECK(polyglue_cancel_source_request(source) == Status::StaleHandle);
        CHECK(polyglue_cancel_token_release(token) == Status::Ok);
        CHECK(!requested(retained));

        Signal signal;
        const auto observer = subscribe(retained, signal);
        CHECK(polyglue_context_close(context) == Status::DrainPending);
        abi::Notification late{&signal, notify, destroy};
        abi::Token rejected{};
        CHECK(polyglue_cancel_token_subscribe(retained, &late, &rejected) == Status::ClosedContext && late.data == &signal);
        CHECK(polyglue_cancel_observer_release(observer) == Status::Ok);
        CHECK(signal.calls == 0 && signal.destroys == 1);
        CHECK(!requested(retained));
        CHECK(polyglue_cancel_token_release(retained) == Status::Ok);
        CHECK(polyglue_context_release(context) == Status::Ok);
    }

    static void verifyRemovalRace() {
        abi::Token context{};
        abi::Token source{};
        abi::Token token{};
        CHECK(polyglue_context_open(nullptr, &context) == Status::Ok);
        CHECK(polyglue_cancel_source_create(context, &source) == Status::Ok);
        CHECK(polyglue_cancel_source_token(source, &token) == Status::Ok);
        polyglue::test::CallbackGate gate;
        Signal entered{&gate};
        Signal removed;
        Signal late;
        const auto active = subscribe(token, entered);
        const auto waiting = subscribe(token, removed);

        // clang-format off
        std::thread worker([&] {
            CHECK(polyglue_cancel_source_request(source) == Status::Ok);
        });
        // clang-format on

        gate.waitUntilEntered();
        CHECK(requested(token));
        CHECK(polyglue_cancel_source_request(source) == Status::Ok);
        CHECK(polyglue_cancel_observer_release(active) == Status::DrainPending);
        CHECK(entered.calls == 1 && entered.destroys == 0);
        CHECK(polyglue_cancel_observer_release(waiting) == Status::Ok);
        CHECK(removed.calls == 0 && removed.destroys == 1);
        const auto completed = subscribe(token, late);
        CHECK(late.calls == 1 && late.destroys == 1);
        CHECK(polyglue_cancel_observer_release(completed) == Status::Ok);
        CHECK(polyglue_cancel_source_release(source) == Status::Ok);
        CHECK(polyglue_cancel_token_release(token) == Status::Ok);
        CHECK(polyglue_context_close(context) == Status::DrainPending);
        gate.allowReturn();
        worker.join();
        CHECK(entered.calls == 1 && entered.destroys == 1);
        CHECK(polyglue_cancel_observer_release(active) == Status::Ok);
        CHECK(polyglue_cancel_observer_release(active) == Status::StaleHandle);
        CHECK(polyglue_context_release(context) == Status::Ok);
    }

    static void verifyRegistrationRace() {
        for (unsigned iteration = 0; iteration < 32; ++iteration) {
            abi::Token context{};
            abi::Token source{};
            abi::Token token{};
            CHECK(polyglue_context_open(nullptr, &context) == Status::Ok);
            CHECK(polyglue_cancel_source_create(context, &source) == Status::Ok);
            CHECK(polyglue_cancel_source_token(source, &token) == Status::Ok);
            std::barrier gate(2);
            Signal signal;

            // clang-format off
            std::thread worker([&] {
                gate.arrive_and_wait();
                CHECK(polyglue_cancel_source_request(source) == Status::Ok);
            });
            // clang-format on

            gate.arrive_and_wait();
            const auto observer = subscribe(token, signal);
            worker.join();
            CHECK(signal.calls == 1 && signal.destroys == 1);
            CHECK(polyglue_cancel_observer_release(observer) == Status::Ok);
            CHECK(polyglue_cancel_source_release(source) == Status::Ok);
            CHECK(polyglue_cancel_token_release(token) == Status::Ok);
            CHECK(polyglue_context_close(context) == Status::Ok);
            CHECK(polyglue_context_release(context) == Status::Ok);
        }
    }

    static void POLYGLUE_CALL preserve(void*) {}

    static abi::Status POLYGLUE_CALL enter(const abi::AsyncInvocation* invocation) {
        *static_cast<abi::AsyncInvocation*>(invocation->cookie) = *invocation;
        return Status::Ok;
    }

    static constexpr abi::ContractId contract{{79}};
    static constexpr abi::AbiHeader table{abi::abiVersion, sizeof(abi::AbiHeader)};

    static abi::Token prepare(abi::Token context, abi::AsyncInvocation& invocation) {
        const abi::ProviderDescriptor descriptor{{abi::abiVersion, sizeof(abi::ProviderDescriptor)}, contract, &table, &invocation, preserve};
        abi::Token provider{};
        CHECK(polyglue_provider_create(context, &descriptor, &provider) == Status::Ok);
        abi::AsyncPayload arguments{};
        abi::Token prepared{};
        CHECK(polyglue_async_prepare(context, provider, contract, sizeof(table), contract, enter, &arguments, &prepared) == Status::Ok);
        CHECK(polyglue_provider_release(provider) == Status::Ok);
        return prepared;
    }

    static void verifySharedOperations() {
        abi::Token context{};
        abi::Token source{};
        abi::Token token{};
        CHECK(polyglue_context_open(nullptr, &context) == Status::Ok);
        CHECK(polyglue_cancel_source_create(context, &source) == Status::Ok);
        CHECK(polyglue_cancel_source_token(source, &token) == Status::Ok);
        polyglue::test::CallbackGate gate;
        Signal signal{&gate};
        const auto blockingObserver = subscribe(token, signal);

        std::array<abi::AsyncInvocation, 4> calls{};
        std::array<abi::Token, 4> operations{};

        for (std::size_t index = 0; index < operations.size(); ++index) {
            const auto prepared = prepare(context, calls[index]);
            const bool observing = index + 1 != operations.size();
            const auto status = observing ? polyglue_async_start_observing(prepared, token, &operations[index]) : polyglue_async_start(prepared, &operations[index]);
            CHECK(status == Status::Ok);
            CHECK(polyglue_async_prepared_release(prepared) == Status::Ok);
        }

        CHECK(polyglue_async_cancel(operations[0]) == Status::Ok);
        CHECK(!requested(token));
        abi::AsyncPayload empty{};
        CHECK(polyglue_async_complete(calls[1].completion, contract, Status::Ok, &empty) == Status::Ok);
        abi::AsyncDelivery delivery{};
        CHECK(polyglue_async_delivery_claim(operations[1], contract, &delivery) == Status::Ok);

        // clang-format off
        std::thread worker([&] {
            CHECK(polyglue_cancel_source_request(source) == Status::Ok);
        });
        // clang-format on

        gate.waitUntilEntered();
        CHECK(polyglue_async_delivery_commit(delivery.owner, Status::Ok) == Status::Cancelled);
        CHECK(polyglue_async_delivery_release(delivery.owner) == Status::Ok);
        CHECK(polyglue_async_complete(calls[2].completion, contract, Status::Ok, &empty) == Status::Cancelled);
        CHECK(polyglue_async_complete(calls[3].completion, contract, Status::Ok, &empty) == Status::Ok);
        gate.allowReturn();
        worker.join();

        for (std::size_t index = 0; index < operations.size(); ++index) {
            const bool cancelled = index + 1 != operations.size();
            std::uint8_t stopped = 0;
            CHECK(polyglue_async_execution_cancelled(calls[index].execution, &stopped) == Status::Ok && stopped == cancelled);

            if (cancelled) {
                abi::Status terminal = Status::Ok;
                CHECK(polyglue_async_observe(operations[index], &terminal) == Status::Ok && terminal == Status::Cancelled);
            }

            CHECK(polyglue_async_execution_end(calls[index].execution) == Status::Ok);
            CHECK(polyglue_async_execution_release(calls[index].execution) == Status::Ok);
            CHECK(polyglue_async_completion_release(calls[index].completion) == Status::Ok);
            CHECK(polyglue_async_operation_release(operations[index]) == Status::Ok);
        }

        abi::AsyncInvocation untouched{};
        const auto prepared = prepare(context, untouched);
        abi::Token rejected{};
        CHECK(polyglue_async_start_observing(prepared, token, &rejected) == Status::Cancelled && rejected.ticket == 0 && untouched.execution.ticket == 0);
        CHECK(polyglue_async_start(prepared, &rejected) == Status::InvalidState);
        CHECK(polyglue_async_prepared_release(prepared) == Status::Ok);

        abi::Token otherContext{};
        abi::Token otherSource{};
        abi::Token otherToken{};
        CHECK(polyglue_context_open(nullptr, &otherContext) == Status::Ok);
        CHECK(polyglue_cancel_source_create(otherContext, &otherSource) == Status::Ok);
        CHECK(polyglue_cancel_source_token(otherSource, &otherToken) == Status::Ok);
        const auto foreign = prepare(context, untouched);
        CHECK(polyglue_async_start_observing(foreign, otherToken, &rejected) == Status::InvalidOrigin && rejected.ticket == 0 && untouched.execution.ticket == 0);
        CHECK(polyglue_async_prepared_release(foreign) == Status::Ok);
        CHECK(polyglue_cancel_token_release(otherToken) == Status::Ok);
        CHECK(polyglue_cancel_source_release(otherSource) == Status::Ok);
        CHECK(polyglue_context_close(otherContext) == Status::Ok);
        CHECK(polyglue_context_release(otherContext) == Status::Ok);

        CHECK(polyglue_cancel_observer_release(blockingObserver) == Status::Ok);
        CHECK(polyglue_cancel_token_release(token) == Status::Ok);
        CHECK(polyglue_cancel_source_release(source) == Status::Ok);
        CHECK(polyglue_context_close(context) == Status::Ok);
        CHECK(polyglue_context_release(context) == Status::Ok);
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
