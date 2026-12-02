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

    static constexpr polyglue_abi_header table{POLYGLUE_ABI_VERSION, sizeof(polyglue_abi_header)};
    static constexpr polyglue_contract_id contract{{63}};
    static constexpr std::uint8_t bytes[] = {1, 2, 3};

    static void POLYGLUE_CALL keep(void*) {}

    static std::uint8_t POLYGLUE_CALL current(void*) {
        return 1;
    }

    static polyglue_status POLYGLUE_CALL submit(void*, polyglue_task task) {
        task.run(task.data);
        return POLYGLUE_OK;
    }

    static polyglue_token open() {
        polyglue_token context{};
        CHECK_STATUS(polyglue_context_open(nullptr, &context), POLYGLUE_OK);
        return context;
    }

    static void close(polyglue_token context) {
        CHECK_STATUS(polyglue_context_close(context), POLYGLUE_OK);
        CHECK_STATUS(polyglue_context_release(context), POLYGLUE_OK);
    }

    static polyglue_token provider(polyglue_token scope) {
        const polyglue_provider_descriptor descriptor{{POLYGLUE_ABI_VERSION, sizeof(polyglue_provider_descriptor)}, contract, &table, nullptr, keep, 0, nullptr};
        polyglue_token owner{};
        CHECK_STATUS(polyglue_provider_create(scope, &descriptor, &owner), POLYGLUE_OK);
        return owner;
    }

    static polyglue_token value(polyglue_token scope) {
        polyglue_token owner{};
        CHECK_STATUS(polyglue_value_copy(scope, POLYGLUE_VALUE_BYTES, {bytes, sizeof(bytes)}, &owner), POLYGLUE_OK);
        return owner;
    }

    static void testRepeatedReleasesAreStale() {
        const auto context = open();
        const auto owner = provider(context);
        const auto bytesOwner = value(context);
        polyglue_token data{};
        polyglue_token source{};
        polyglue_token producer{};
        polyglue_token stream{};
        CHECK_STATUS(polyglue_data_copy(context, {bytes, sizeof(bytes)}, &data), POLYGLUE_OK);
        CHECK_STATUS(polyglue_cancel_source_create(context, &source), POLYGLUE_OK);
        CHECK_STATUS(polyglue_stream_create(context, 1, &producer, &stream), POLYGLUE_OK);

        CHECK_STATUS(polyglue_provider_release(owner), POLYGLUE_OK);
        CHECK_STATUS(polyglue_provider_release(owner), POLYGLUE_STALE_HANDLE);
        polyglue_provider_call call{};
        CHECK_STATUS(polyglue_provider_enter(owner, contract, sizeof(table), &call, nullptr), POLYGLUE_STALE_HANDLE);
        CHECK_STATUS(polyglue_value_release(bytesOwner), POLYGLUE_OK);
        CHECK_STATUS(polyglue_value_release(bytesOwner), POLYGLUE_STALE_HANDLE);
        CHECK_STATUS(polyglue_data_release(data), POLYGLUE_OK);
        CHECK_STATUS(polyglue_data_release(data), POLYGLUE_STALE_HANDLE);
        CHECK_STATUS(polyglue_cancel_source_release(source), POLYGLUE_OK);
        CHECK_STATUS(polyglue_cancel_source_release(source), POLYGLUE_STALE_HANDLE);
        CHECK_STATUS(polyglue_stream_release(stream), POLYGLUE_OK);
        CHECK_STATUS(polyglue_stream_release(stream), POLYGLUE_STALE_HANDLE);
        CHECK_STATUS(polyglue_stream_release(producer), POLYGLUE_OK);

        close(context);
        CHECK_STATUS(polyglue_context_release(context), POLYGLUE_STALE_HANDLE);
    }

    static void testTicketsOfAnotherKindAreRejected() {
        const auto context = open();
        const auto owner = provider(context);
        const auto bytesOwner = value(context);

        CHECK_STATUS(polyglue_provider_release(bytesOwner), POLYGLUE_WRONG_HANDLE_KIND);
        CHECK_STATUS(polyglue_value_release(owner), POLYGLUE_WRONG_HANDLE_KIND);
        CHECK_STATUS(polyglue_data_release(owner), POLYGLUE_WRONG_HANDLE_KIND);
        CHECK_STATUS(polyglue_cancel_source_release(bytesOwner), POLYGLUE_WRONG_HANDLE_KIND);
        CHECK_STATUS(polyglue_provider_release(context), POLYGLUE_WRONG_HANDLE_KIND);

        CHECK_STATUS(polyglue_provider_release(owner), POLYGLUE_OK);
        CHECK_STATUS(polyglue_value_release(bytesOwner), POLYGLUE_OK);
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

        CHECK_STATUS(polyglue_provider_release(forged), POLYGLUE_INVALID_ORIGIN);
        polyglue_token copy{};
        CHECK_STATUS(polyglue_value_copy(forgedContext, POLYGLUE_VALUE_BYTES, {bytes, sizeof(bytes)}, &copy), POLYGLUE_INVALID_ORIGIN);
        CHECK_STATUS(polyglue_context_close(forgedContext), POLYGLUE_INVALID_ORIGIN);

        CHECK_STATUS(polyglue_provider_release(owner), POLYGLUE_OK);
        close(context);
    }

    static void testClosedContextsRejectNewObjects() {
        const auto context = open();
        CHECK_STATUS(polyglue_context_close(context), POLYGLUE_OK);

        const polyglue_provider_descriptor descriptor{{POLYGLUE_ABI_VERSION, sizeof(polyglue_provider_descriptor)}, contract, &table, nullptr, keep, 0, nullptr};
        polyglue_token owner{};
        CHECK_STATUS(polyglue_provider_create(context, &descriptor, &owner), POLYGLUE_CLOSED_CONTEXT);
        CHECK_STATUS(polyglue_value_copy(context, POLYGLUE_VALUE_BYTES, {bytes, sizeof(bytes)}, &owner), POLYGLUE_CLOSED_CONTEXT);
        CHECK_STATUS(polyglue_cancel_source_create(context, &owner), POLYGLUE_CLOSED_CONTEXT);
        CHECK(owner.ticket == 0);

        CHECK_STATUS(polyglue_context_release(context), POLYGLUE_OK);
    }

    static void testClosedAttachmentsRejectNewProviders() {
        const auto context = open();
        const polyglue_executor executor{{POLYGLUE_ABI_VERSION, sizeof(polyglue_executor)}, nullptr, current, submit, keep};
        polyglue_token attachment{};
        CHECK_STATUS(polyglue_context_attach(context, &executor, &attachment), POLYGLUE_OK);
        CHECK_STATUS(polyglue_attachment_close(attachment), POLYGLUE_OK);

        const polyglue_provider_descriptor descriptor{{POLYGLUE_ABI_VERSION, sizeof(polyglue_provider_descriptor)}, contract, &table, nullptr, keep, 0, nullptr};
        polyglue_token owner{};
        CHECK_STATUS(polyglue_provider_create(attachment, &descriptor, &owner), POLYGLUE_CLOSED_ATTACHMENT);

        CHECK_STATUS(polyglue_attachment_release(attachment), POLYGLUE_OK);
        CHECK_STATUS(polyglue_attachment_release(attachment), POLYGLUE_STALE_HANDLE);
        close(context);
    }
};

}  // namespace polyglue::test

int main() {
    return polyglue::test::HostMisuseTest::run();
}
