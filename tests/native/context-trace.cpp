#include <polyglue/abi.h>
#include <polyglue/async.h>
#include <polyglue/executor.h>

#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <vector>

namespace polyglue::test {

class ContextTraceTest {
   public:
#define CHECK(condition)                                                                 \
    do {                                                                                 \
        if (!(condition)) {                                                              \
            std::fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            std::abort();                                                                \
        }                                                                                \
    } while (0)

    struct Fixture {
        abi::AsyncInvocation invocation{};
    };

    static constexpr abi::AbiHeader table{abi::abiVersion, sizeof(abi::AbiHeader)};
    static constexpr abi::ContractId contract{{48}};

    static void POLYGLUE_CALL noop(void*) {}

    static uint8_t POLYGLUE_CALL alwaysCurrent(void*) {
        return 1;
    }

    static abi::Status POLYGLUE_CALL rejectTasks(void*, abi::Task) {
        return Status::SchedulerRejected;
    }

    static abi::Status POLYGLUE_CALL enter(const abi::AsyncInvocation* invocation) {
        static_cast<Fixture*>(invocation->cookie)->invocation = *invocation;
        return Status::Ok;
    }

    static abi::ContextOptions options(uint32_t traceEnabled) {
        abi::ContextOptions options{};
        options.header = {abi::abiVersion, sizeof(abi::ContextOptions)};
        options.traceEnabled = traceEnabled;
        return options;
    }

    static abi::Token open(uint32_t traceEnabled) {
        const auto chosen = options(traceEnabled);
        abi::Token context{};
        CHECK(polyglue_context_open(&chosen, &context, nullptr) == Status::Ok);
        return context;
    }

    static abi::Token provider(abi::Token scope, Fixture& fixture) {
        abi::Token owner{};
        const abi::ProviderDescriptor descriptor{{abi::abiVersion, sizeof(abi::ProviderDescriptor)}, contract, &table, &fixture, noop};
        CHECK(polyglue_provider_create(scope, &descriptor, &owner, nullptr) == Status::Ok);
        return owner;
    }

    static std::vector<abi::TraceEvent> drain(abi::Token context, uint64_t& dropped) {
        std::vector<abi::TraceEvent> events(2048);
        uint32_t count = 0;
        CHECK(polyglue_context_trace_read(context, events.data(), static_cast<uint32_t>(events.size()), &count, &dropped, nullptr) == Status::Ok);
        events.resize(count);
        return events;
    }

    // A context without tracing keeps nothing, and malformed options or reads fail without touching anything.
    static void tracingIsOffByDefault() {
        const auto context = open(0);
        Fixture fixture;
        const auto owner = provider(context, fixture);
        uint64_t dropped = 7;
        CHECK(drain(context, dropped).empty() && dropped == 0);

        abi::Token defaults{};
        CHECK(polyglue_context_open(nullptr, &defaults, nullptr) == Status::Ok);
        CHECK(drain(defaults, dropped).empty() && dropped == 0);

        auto invalid = options(2);
        abi::Token rejected{};
        CHECK(polyglue_context_open(&invalid, &rejected, nullptr) == Status::InvalidDescriptor && rejected.ticket == 0);
        invalid = options(1);
        invalid.reserved = 1;
        CHECK(polyglue_context_open(&invalid, &rejected, nullptr) == Status::InvalidDescriptor && rejected.ticket == 0);

        abi::TraceEvent event{};
        uint32_t count = 0;
        CHECK(polyglue_context_trace_read(context, &event, 1, nullptr, &dropped, nullptr) == Status::InvalidArgument);
        CHECK(polyglue_context_trace_read(context, &event, 1, &count, nullptr, nullptr) == Status::InvalidArgument);
        CHECK(polyglue_context_trace_read(context, nullptr, 1, &count, &dropped, nullptr) == Status::InvalidArgument);
        CHECK(polyglue_context_trace_read(context, nullptr, 0, &count, &dropped, nullptr) == Status::Ok && count == 0);
        CHECK(polyglue_context_trace_read(abi::Token{}, &event, 1, &count, &dropped, nullptr) != Status::Ok && count == 0 && dropped == 0);

        CHECK(polyglue_provider_release(owner, nullptr) == Status::Ok);

        for (const auto& closed : {context, defaults}) {
            CHECK(polyglue_context_close(closed, nullptr) == Status::Ok);
            CHECK(polyglue_context_release(closed, nullptr) == Status::Ok);
        }
    }

    // A traced context records each transition once, in order, under runtime-generated IDs, and a reader with a small buffer takes the oldest events first.
    static void transitionsAreTracedInOrder() {
        const auto context = open(1);
        static constexpr abi::Executor ownerExecutor{{abi::abiVersion, sizeof(abi::Executor)}, nullptr, alwaysCurrent, rejectTasks, nullptr};
        abi::Token attachment{};
        CHECK(polyglue_context_attach(context, &ownerExecutor, abi::entryOwnerThread, &attachment, nullptr) == Status::Ok);
        Fixture fixture;
        const auto owner = provider(attachment, fixture);
        abi::AsyncPayload arguments{&fixture, noop, sizeof(fixture)};
        abi::AsyncPayload moreArguments{&fixture, noop, sizeof(fixture)};
        abi::Token prepared{};
        abi::Token preparedAgain{};
        abi::Token completed{};
        abi::Token cancelled{};
        CHECK(polyglue_async_prepare(context, owner, contract, sizeof(table), contract, enter, &arguments, &prepared, nullptr) == Status::Ok);
        CHECK(polyglue_async_start(prepared, &completed, nullptr) == Status::Ok);
        const auto first = fixture.invocation;
        abi::AsyncPayload failure{};
        CHECK(polyglue_async_complete(first.completion, contract, Status::ProviderFailed, &failure, nullptr) == Status::Ok);
        CHECK(polyglue_async_prepare(context, owner, contract, sizeof(table), contract, enter, &moreArguments, &preparedAgain, nullptr) == Status::Ok);
        CHECK(polyglue_async_start(preparedAgain, &cancelled, nullptr) == Status::Ok);
        const auto second = fixture.invocation;
        CHECK(polyglue_async_cancel(cancelled, nullptr) == Status::Ok);
        CHECK(polyglue_async_cancel(cancelled, nullptr) == Status::Ok);
        CHECK(polyglue_attachment_close(attachment, nullptr) == Status::DrainPending);

        abi::TraceEvent oldest{};
        uint32_t count = 0;
        uint64_t dropped = 9;
        CHECK(polyglue_context_trace_read(context, &oldest, 1, &count, &dropped, nullptr) == Status::Ok && count == 1 && dropped == 0);
        CHECK(oldest.transition == abi::traceContextOpened && oldest.context != 0 && oldest.attachment == 0 && oldest.operation == 0);

        const auto events = drain(context, dropped);
        const std::array expected{abi::traceAttachmentOpened, abi::traceProviderCreated, abi::traceOperationStarted, abi::traceOperationCompleted, abi::traceOperationStarted, abi::traceOperationCancelling, abi::traceAttachmentClosing};
        CHECK(events.size() == expected.size() && dropped == 0);

        for (std::size_t index = 0; index < expected.size(); ++index) {
            CHECK(events[index].transition == expected[index] && events[index].context == oldest.context);
            CHECK(events[index].elapsedNanoseconds >= (index == 0 ? oldest.elapsedNanoseconds : events[index - 1].elapsedNanoseconds));
        }

        const auto attachmentId = events[0].attachment;
        CHECK(attachmentId != 0 && attachmentId != oldest.context && events[1].attachment == attachmentId && events[6].attachment == attachmentId);
        CHECK(events[2].operation != 0 && events[3].operation == events[2].operation && events[3].status == Status::ProviderFailed);
        CHECK(events[4].operation != 0 && events[4].operation != events[2].operation && events[5].operation == events[4].operation);
        CHECK(drain(context, dropped).empty() && dropped == 0);

        for (const auto& invocation : {first, second}) {
            CHECK(polyglue_async_execution_end(invocation.execution, nullptr) == Status::Ok);
            CHECK(polyglue_async_execution_release(invocation.execution, nullptr) == Status::Ok);
            CHECK(polyglue_async_completion_release(invocation.completion, nullptr) == Status::Ok);
        }

        CHECK(polyglue_async_operation_release(completed, nullptr) == Status::Ok);
        CHECK(polyglue_async_operation_release(cancelled, nullptr) == Status::Ok);
        CHECK(polyglue_async_prepared_release(prepared, nullptr) == Status::Ok);
        CHECK(polyglue_async_prepared_release(preparedAgain, nullptr) == Status::Ok);
        CHECK(polyglue_provider_release(owner, nullptr) == Status::Ok);
        CHECK(polyglue_attachment_await_closed(attachment, 1000, nullptr) == Status::Ok);
        CHECK(polyglue_attachment_release(attachment, nullptr) == Status::Ok);
        CHECK(polyglue_context_close(context, nullptr) == Status::Ok);
        CHECK(polyglue_context_close(context, nullptr) == Status::Ok);
        const auto closing = drain(context, dropped);
        CHECK(closing.size() == 1 && closing[0].transition == abi::traceContextClosing && dropped == 0);
        CHECK(polyglue_context_release(context, nullptr) == Status::Ok);
    }

    // The log keeps a bounded number of events, counts every event it could not keep and reports each drop once.
    static void aFullLogCountsDroppedEvents() {
        const auto context = open(1);
        Fixture fixture;
        std::vector<abi::Token> owners;

        for (int index = 0; index < 1100; ++index) {
            owners.push_back(provider(context, fixture));
        }

        uint64_t dropped = 0;
        const auto events = drain(context, dropped);
        CHECK(events.size() == 1024 && events[0].transition == abi::traceContextOpened && dropped == 77);
        CHECK(drain(context, dropped).empty() && dropped == 0);
        owners.push_back(provider(context, fixture));
        CHECK(drain(context, dropped).size() == 1 && dropped == 0);

        for (const auto& owner : owners) {
            CHECK(polyglue_provider_release(owner, nullptr) == Status::Ok);
        }

        CHECK(polyglue_context_close(context, nullptr) == Status::Ok);
        CHECK(polyglue_context_release(context, nullptr) == Status::Ok);
    }
};

}  // namespace polyglue::test

int main() {
    polyglue::test::ContextTraceTest::tracingIsOffByDefault();
    polyglue::test::ContextTraceTest::transitionsAreTracedInOrder();
    polyglue::test::ContextTraceTest::aFullLogCountsDroppedEvents();
    std::puts("Context traces passed");
    return 0;
}
