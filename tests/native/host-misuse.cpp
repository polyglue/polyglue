#include <polyglue/abi.h>
#include <polyglue/cancellation.h>
#include <polyglue/data.h>
#include <polyglue/executor.h>
#include <polyglue/stream.h>
#include <polyglue/value.h>

#include <cstdint>
#include <cstdio>
#include <cstdlib>

namespace polyglue::test {

// Seeds the misuse a host can make with the C ABI and requires the documented typed status for each one: a stale or repeated release, a ticket of another kind, a forged origin, and use after a context or attachment closes.
class HostMisuseTest {
   public:
    static int run() {
        testRepeatedReleasesAreStale();
        testTicketsOfAnotherKindAreRejected();
        testForgedOriginsAreRejected();
        testClosedContextsRejectNewObjects();
        testClosedAttachmentsRejectNewProviders();
        std::puts("Host misuse diagnostics passed");
        return EXIT_SUCCESS;
    }

   private:
#define CHECK_STATUS(call, expected)                                                                                                  \
    do {                                                                                                                              \
        const auto actual = (call);                                                                                                   \
        if (actual != (expected)) {                                                                                                   \
            std::fprintf(stderr, "Line %d: %s returned %s, expected %s\n", __LINE__, #call, polyglue_status_name(actual), #expected); \
            std::abort();                                                                                                             \
        }                                                                                                                             \
    } while (0)

#define CHECK(condition)                                                                 \
    do {                                                                                 \
        if (!(condition)) {                                                              \
            std::fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            std::abort();                                                                \
        }                                                                                \
    } while (0)

    static constexpr abi::AbiHeader table{abi::abiVersion, sizeof(abi::AbiHeader)};
    static constexpr abi::ContractId contract{{63}};
    static constexpr std::uint8_t bytes[] = {1, 2, 3};

    static void POLYGLUE_CALL keep(void*) {}

    static std::uint8_t POLYGLUE_CALL current(void*) {
        return 1;
    }

    static abi::Status POLYGLUE_CALL submit(void*, abi::Task task) {
        task.run(task.data);
        return Status::Ok;
    }

    static abi::Token open() {
        abi::Token context{};
        CHECK_STATUS(polyglue_context_open(nullptr, &context, nullptr), Status::Ok);
        return context;
    }

    static void close(abi::Token context) {
        CHECK_STATUS(polyglue_context_close(context, nullptr), Status::Ok);
        CHECK_STATUS(polyglue_context_release(context, nullptr), Status::Ok);
    }

    static abi::Token provider(abi::Token scope) {
        const abi::ProviderDescriptor descriptor{{abi::abiVersion, sizeof(abi::ProviderDescriptor)}, contract, &table, nullptr, keep, 0, nullptr};
        abi::Token owner{};
        CHECK_STATUS(polyglue_provider_create(scope, &descriptor, &owner, nullptr), Status::Ok);
        return owner;
    }

    static abi::Token value(abi::Token scope) {
        abi::Token owner{};
        CHECK_STATUS(polyglue_value_copy(scope, abi::valueBytes, {bytes, sizeof(bytes)}, &owner, nullptr), Status::Ok);
        return owner;
    }

    static void testRepeatedReleasesAreStale() {
        const auto context = open();
        const auto owner = provider(context);
        const auto bytesOwner = value(context);
        abi::Token data{};
        abi::Token source{};
        abi::Token producer{};
        abi::Token stream{};
        CHECK_STATUS(polyglue_data_copy(context, {bytes, sizeof(bytes)}, &data, nullptr), Status::Ok);
        CHECK_STATUS(polyglue_cancel_source_create(context, &source, nullptr), Status::Ok);
        CHECK_STATUS(polyglue_stream_create(context, 1, &producer, &stream, nullptr), Status::Ok);

        CHECK_STATUS(polyglue_provider_release(owner, nullptr), Status::Ok);
        CHECK_STATUS(polyglue_provider_release(owner, nullptr), Status::StaleHandle);
        abi::ProviderCall call{};
        CHECK_STATUS(polyglue_provider_enter(owner, contract, sizeof(table), &call, nullptr), Status::StaleHandle);
        CHECK_STATUS(polyglue_value_release(bytesOwner, nullptr), Status::Ok);
        CHECK_STATUS(polyglue_value_release(bytesOwner, nullptr), Status::StaleHandle);
        CHECK_STATUS(polyglue_data_release(data, nullptr), Status::Ok);
        CHECK_STATUS(polyglue_data_release(data, nullptr), Status::StaleHandle);
        CHECK_STATUS(polyglue_cancel_source_release(source, nullptr), Status::Ok);
        CHECK_STATUS(polyglue_cancel_source_release(source, nullptr), Status::StaleHandle);
        CHECK_STATUS(polyglue_stream_release(stream, nullptr), Status::Ok);
        CHECK_STATUS(polyglue_stream_release(stream, nullptr), Status::StaleHandle);
        CHECK_STATUS(polyglue_stream_release(producer, nullptr), Status::Ok);

        close(context);
        CHECK_STATUS(polyglue_context_release(context, nullptr), Status::StaleHandle);
    }

    static void testTicketsOfAnotherKindAreRejected() {
        const auto context = open();
        const auto owner = provider(context);
        const auto bytesOwner = value(context);

        CHECK_STATUS(polyglue_provider_release(bytesOwner, nullptr), Status::WrongHandleKind);
        CHECK_STATUS(polyglue_value_release(owner, nullptr), Status::WrongHandleKind);
        CHECK_STATUS(polyglue_data_release(owner, nullptr), Status::WrongHandleKind);
        CHECK_STATUS(polyglue_cancel_source_release(bytesOwner, nullptr), Status::WrongHandleKind);
        CHECK_STATUS(polyglue_provider_release(context, nullptr), Status::WrongHandleKind);

        CHECK_STATUS(polyglue_provider_release(owner, nullptr), Status::Ok);
        CHECK_STATUS(polyglue_value_release(bytesOwner, nullptr), Status::Ok);
        close(context);
    }

    // A ticket keeps its number but carries another process origin, as a ticket copied from another runtime would.
    static void testForgedOriginsAreRejected() {
        const auto context = open();
        const auto owner = provider(context);
        auto forged = owner;
        forged.origin[0] ^= 1;
        auto forgedContext = context;
        forgedContext.origin[1] ^= 1;

        CHECK_STATUS(polyglue_provider_release(forged, nullptr), Status::InvalidOrigin);
        abi::Token copy{};
        CHECK_STATUS(polyglue_value_copy(forgedContext, abi::valueBytes, {bytes, sizeof(bytes)}, &copy, nullptr), Status::InvalidOrigin);
        CHECK_STATUS(polyglue_context_close(forgedContext, nullptr), Status::InvalidOrigin);

        CHECK_STATUS(polyglue_provider_release(owner, nullptr), Status::Ok);
        close(context);
    }

    static void testClosedContextsRejectNewObjects() {
        const auto context = open();
        CHECK_STATUS(polyglue_context_close(context, nullptr), Status::Ok);

        const abi::ProviderDescriptor descriptor{{abi::abiVersion, sizeof(abi::ProviderDescriptor)}, contract, &table, nullptr, keep, 0, nullptr};
        abi::Token owner{};
        CHECK_STATUS(polyglue_provider_create(context, &descriptor, &owner, nullptr), Status::ClosedContext);
        CHECK_STATUS(polyglue_value_copy(context, abi::valueBytes, {bytes, sizeof(bytes)}, &owner, nullptr), Status::ClosedContext);
        CHECK_STATUS(polyglue_cancel_source_create(context, &owner, nullptr), Status::ClosedContext);
        CHECK(owner.ticket == 0);

        CHECK_STATUS(polyglue_context_release(context, nullptr), Status::Ok);
    }

    static void testClosedAttachmentsRejectNewProviders() {
        const auto context = open();
        const abi::Executor executor{{abi::abiVersion, sizeof(abi::Executor)}, nullptr, current, submit, keep};
        abi::Token attachment{};
        CHECK_STATUS(polyglue_context_attach(context, &executor, abi::entryOwnerThread, &attachment, nullptr), Status::Ok);
        CHECK_STATUS(polyglue_attachment_close(attachment, nullptr), Status::Ok);

        const abi::ProviderDescriptor descriptor{{abi::abiVersion, sizeof(abi::ProviderDescriptor)}, contract, &table, nullptr, keep, 0, nullptr};
        abi::Token owner{};
        CHECK_STATUS(polyglue_provider_create(attachment, &descriptor, &owner, nullptr), Status::ClosedAttachment);

        CHECK_STATUS(polyglue_attachment_release(attachment, nullptr), Status::Ok);
        CHECK_STATUS(polyglue_attachment_release(attachment, nullptr), Status::StaleHandle);
        close(context);
    }
};

}  // namespace polyglue::test

int main() {
    return polyglue::test::HostMisuseTest::run();
}
