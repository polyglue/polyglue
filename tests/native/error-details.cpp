#include <polyglue/error-details.h>

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <set>
#include <string>
#include <string_view>

namespace polyglue::test {

class ErrorDetailsTest {
   public:
    static inline thread_local int allocationsBeforeFailure = -1;

#define CHECK(condition)                                                                 \
    do {                                                                                 \
        if (!(condition)) {                                                              \
            std::fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            std::abort();                                                                \
        }                                                                                \
    } while (0)

    static polyglue_bytes_view view(std::string_view text) {
        return polyglue_bytes_view{reinterpret_cast<const std::uint8_t*>(text.data()), text.size()};
    }

    static bool equal(polyglue_bytes_view actual, std::string_view expected) {
        return actual.size == expected.size() && (expected.empty() || std::memcmp(actual.data, expected.data(), expected.size()) == 0);
    }

    static void testEveryStatusHasOneSymbolicName() {
        std::set<std::string> names;

        for (polyglue_status status = POLYGLUE_OK; status <= POLYGLUE_STATUS_LAST; ++status) {
            const char* name = polyglue_status_name(status);
            CHECK(name != nullptr && names.insert(name).second);
        }

        CHECK(std::strcmp(polyglue_status_name(POLYGLUE_NOT_READY), "NOT_READY") == 0);
        CHECK(std::strcmp(polyglue_status_name(POLYGLUE_DEADLINE_EXCEEDED), "DEADLINE_EXCEEDED") == 0);
        CHECK(polyglue_status_name(POLYGLUE_STATUS_LAST + 1) == nullptr);
    }

    static void testDetailsCopyCodeOperationPhaseAndMessage() {
        const std::string message(128, 'm');
        polyglue_error_details* details = nullptr;
        CHECK(polyglue_error_details_create(POLYGLUE_CONVERSION_FAILED, view("demo.Store.save"), view("argument"), view(message), &details) == POLYGLUE_OK);
        CHECK(details != nullptr && polyglue_error_details_code(details) == POLYGLUE_CONVERSION_FAILED);
        CHECK(equal(polyglue_error_details_operation(details), "demo.Store.save") && equal(polyglue_error_details_phase(details), "argument") && equal(polyglue_error_details_message(details), message));
        polyglue_error_details_destroy(details);
        polyglue_error_details_destroy(nullptr);
    }

    static void testDetailsRejectInvalidInputWithoutOutput() {
        const std::string longText(POLYGLUE_MAX_ERROR_DETAIL_BYTES + 1, 'x');
        const std::uint8_t invalidUtf8[] = {0xC0, 0x80};
        const polyglue_bytes_view invalid{invalidUtf8, sizeof(invalidUtf8)};
        const polyglue_bytes_view missing{nullptr, 1};
        polyglue_error_details* details = nullptr;

        CHECK(polyglue_error_details_create(POLYGLUE_OK, view("op"), view("phase"), view("message"), &details) == POLYGLUE_INVALID_ARGUMENT);
        CHECK(polyglue_error_details_create(POLYGLUE_STATUS_LAST + 1, view("op"), view("phase"), view("message"), &details) == POLYGLUE_INVALID_ARGUMENT);
        CHECK(polyglue_error_details_create(POLYGLUE_INTERNAL_ERROR, invalid, view("phase"), view("message"), &details) == POLYGLUE_INVALID_ARGUMENT);
        CHECK(polyglue_error_details_create(POLYGLUE_INTERNAL_ERROR, view("op"), missing, view("message"), &details) == POLYGLUE_INVALID_ARGUMENT);
        CHECK(polyglue_error_details_create(POLYGLUE_INTERNAL_ERROR, view("op"), view("phase"), view(longText), &details) == POLYGLUE_INVALID_ARGUMENT);
        CHECK(polyglue_error_details_create(POLYGLUE_INTERNAL_ERROR, view("op"), view("phase"), view("message"), nullptr) == POLYGLUE_INVALID_ARGUMENT);
        CHECK(details == nullptr);

        CHECK(polyglue_error_details_create(POLYGLUE_INTERNAL_ERROR, view(""), view(""), view(""), &details) == POLYGLUE_OK);
        polyglue_error_details* occupied = details;
        CHECK(polyglue_error_details_create(POLYGLUE_INTERNAL_ERROR, view("op"), view("phase"), view("message"), &details) == POLYGLUE_INVALID_ARGUMENT && details == occupied);
        polyglue_error_details_destroy(details);
    }

    static void testAllocationFailureKeepsTheStatusAndAllocatesNoDetails() {
        const std::string message(256, 'm');
        polyglue_status created = POLYGLUE_RESOURCE_EXHAUSTED;

        for (int failure = 0; created == POLYGLUE_RESOURCE_EXHAUSTED; ++failure) {
            polyglue_error_details* details = nullptr;
            allocationsBeforeFailure = failure;
            created = polyglue_error_details_create(POLYGLUE_PROVIDER_FAILED, view(message), view(message), view(message), &details);
            const char* name = polyglue_status_name(POLYGLUE_RESOURCE_EXHAUSTED);
            allocationsBeforeFailure = -1;

            CHECK(std::strcmp(name, "RESOURCE_EXHAUSTED") == 0);
            CHECK(created == POLYGLUE_OK || (created == POLYGLUE_RESOURCE_EXHAUSTED && details == nullptr));
            polyglue_error_details_destroy(details);
        }
    }

    // Publishing fills only an empty output, so the innermost failure of nested calls keeps its details.
    static void testPublishFillsOnlyAnEmptyOutput() {
        polyglue_error_details_publish(nullptr, POLYGLUE_PROVIDER_FAILED, view("op"), view("phase"), view("message"));

        polyglue_error_details* details = nullptr;
        polyglue_error_details_publish(&details, POLYGLUE_OK, view("op"), view("phase"), view("message"));
        CHECK(details == nullptr);

        polyglue_error_details_publish(&details, POLYGLUE_PROVIDER_FAILED, view("demo.Store.load"), view("provider"), view("The disk is gone"));
        polyglue_error_details* first = details;
        polyglue_error_details_publish(&details, POLYGLUE_INTERNAL_ERROR, view("demo.Store.save"), view("call"), view("INTERNAL_ERROR"));

        CHECK(details == first && polyglue_error_details_code(details) == POLYGLUE_PROVIDER_FAILED);
        CHECK(equal(polyglue_error_details_operation(details), "demo.Store.load") && equal(polyglue_error_details_phase(details), "provider") && equal(polyglue_error_details_message(details), "The disk is gone"));
        polyglue_error_details_destroy(details);
    }

    // A long message is cut at a UTF-8 boundary and invalid text becomes the status name, so a provider's own text always crosses safely.
    static void testPublishBoundsAndRepairsText() {
        const std::string longMessage = std::string(POLYGLUE_MAX_ERROR_DETAIL_BYTES - 1, 'a') + "\xC3\xA9";
        const std::uint8_t invalidUtf8[] = {0xC0, 0x80};
        polyglue_error_details* details = nullptr;

        polyglue_error_details_publish(&details, POLYGLUE_PROVIDER_FAILED, view("op"), view("phase"), view(longMessage));
        CHECK(details != nullptr && polyglue_error_details_message(details).size == POLYGLUE_MAX_ERROR_DETAIL_BYTES - 1);
        polyglue_error_details_destroy(details);

        details = nullptr;
        polyglue_error_details_publish(&details, POLYGLUE_PROVIDER_FAILED, view("op"), view("phase"), polyglue_bytes_view{invalidUtf8, sizeof(invalidUtf8)});
        CHECK(details != nullptr && equal(polyglue_error_details_message(details), "PROVIDER_FAILED"));
        polyglue_error_details_destroy(details);
    }

    // Failing to allocate the details leaves the output empty, and the caller keeps its own status.
    static void testPublishUnderAllocationFailureLeavesNoDetails() {
        bool published = false;

        for (int failure = 0; !published; ++failure) {
            polyglue_error_details* details = nullptr;
            allocationsBeforeFailure = failure;
            polyglue_error_details_publish(&details, POLYGLUE_PROVIDER_FAILED, view("demo.Store.load"), view("provider"), view("The disk is gone"));
            allocationsBeforeFailure = -1;

            published = details != nullptr;
            CHECK(!published || equal(polyglue_error_details_message(details), "The disk is gone"));
            polyglue_error_details_destroy(details);
        }
    }
};

}  // namespace polyglue::test

using polyglue::test::ErrorDetailsTest;

void* operator new(std::size_t size) {
    if (ErrorDetailsTest::allocationsBeforeFailure == 0) {
        throw std::bad_alloc();
    }

    if (ErrorDetailsTest::allocationsBeforeFailure > 0) {
        --ErrorDetailsTest::allocationsBeforeFailure;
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
    ErrorDetailsTest::testEveryStatusHasOneSymbolicName();
    ErrorDetailsTest::testDetailsCopyCodeOperationPhaseAndMessage();
    ErrorDetailsTest::testDetailsRejectInvalidInputWithoutOutput();
    ErrorDetailsTest::testAllocationFailureKeepsTheStatusAndAllocatesNoDetails();
    ErrorDetailsTest::testPublishFillsOnlyAnEmptyOutput();
    ErrorDetailsTest::testPublishBoundsAndRepairsText();
    ErrorDetailsTest::testPublishUnderAllocationFailureLeavesNoDetails();
}
