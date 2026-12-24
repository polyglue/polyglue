#include <polyglue/bootstrap.h>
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
#include <tuple>
#include <type_traits>

namespace polyglue::test {

class ErrorDetailsTest {
   public:
    // The parameters of a runtime function without its details output, which is always the last one.
    template <typename Taken, typename... Rest>
    struct Leading;

    template <typename... Taken>
    struct Leading<std::tuple<Taken...>, abi::ErrorDetails**> {
        using Type = std::tuple<Taken...>;
    };

    template <typename... Taken, typename First, typename... Rest>
        requires(sizeof...(Rest) > 0)
    struct Leading<std::tuple<Taken...>, First, Rest...> {
        using Type = typename Leading<std::tuple<Taken..., First>, Rest...>::Type;
    };

    template <typename... Parameters>
    using LeadingParameters = std::type_identity<typename Leading<std::tuple<>, Parameters...>::Type>;

    static inline thread_local int allocationsBeforeFailure = -1;

    // A code the C ABI does not define, such as a C caller could pass.
    static constexpr Status beyondLast = static_cast<Status>(static_cast<std::uint32_t>(Status::MissingBinary) + 1);

#define CHECK(condition)                                                                 \
    do {                                                                                 \
        if (!(condition)) {                                                              \
            std::fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            std::abort();                                                                \
        }                                                                                \
    } while (0)

    static abi::BytesView view(std::string_view text) {
        return abi::BytesView{reinterpret_cast<const std::uint8_t*>(text.data()), text.size()};
    }

    static bool equal(abi::BytesView actual, std::string_view expected) {
        return actual.size == expected.size() && (expected.empty() || std::memcmp(actual.data, expected.data(), expected.size()) == 0);
    }

    static void testEveryStatusHasOneSymbolicName() {
        std::set<std::string> names;

        for (std::uint32_t code = 0; code <= static_cast<std::uint32_t>(Status::MissingBinary); ++code) {
            const char* name = polyglue_status_name(static_cast<Status>(code));
            CHECK(name != nullptr && names.insert(name).second);
        }

        CHECK(std::strcmp(polyglue_status_name(Status::NotReady), "NOT_READY") == 0);
        CHECK(std::strcmp(polyglue_status_name(Status::DeadlineExceeded), "DEADLINE_EXCEEDED") == 0);
        CHECK(polyglue_status_name(beyondLast) == nullptr);
    }

    static void testDetailsCopyCodeOperationPhaseAndMessage() {
        const std::string message(128, 'm');
        abi::ErrorDetails* details = nullptr;
        CHECK(polyglue_error_details_create(Status::ConversionFailed, view("demo.Store.save"), view("argument"), view(message), &details) == Status::Ok);
        CHECK(details != nullptr && polyglue_error_details_code(details) == Status::ConversionFailed);
        CHECK(equal(polyglue_error_details_operation(details), "demo.Store.save") && equal(polyglue_error_details_phase(details), "argument") && equal(polyglue_error_details_message(details), message));
        polyglue_error_details_destroy(details);
        polyglue_error_details_destroy(nullptr);
    }

    static void testDetailsRejectInvalidInputWithoutOutput() {
        const std::string longText(abi::maxErrorDetailBytes + 1, 'x');
        const std::uint8_t invalidUtf8[] = {0xC0, 0x80};
        const abi::BytesView invalid{invalidUtf8, sizeof(invalidUtf8)};
        const abi::BytesView missing{nullptr, 1};
        abi::ErrorDetails* details = nullptr;

        CHECK(polyglue_error_details_create(Status::Ok, view("op"), view("phase"), view("message"), &details) == Status::InvalidArgument);
        CHECK(polyglue_error_details_create(beyondLast, view("op"), view("phase"), view("message"), &details) == Status::InvalidArgument);
        CHECK(polyglue_error_details_create(Status::InternalError, invalid, view("phase"), view("message"), &details) == Status::InvalidArgument);
        CHECK(polyglue_error_details_create(Status::InternalError, view("op"), missing, view("message"), &details) == Status::InvalidArgument);
        CHECK(polyglue_error_details_create(Status::InternalError, view("op"), view("phase"), view(longText), &details) == Status::InvalidArgument);
        CHECK(polyglue_error_details_create(Status::InternalError, view("op"), view("phase"), view("message"), nullptr) == Status::InvalidArgument);
        CHECK(details == nullptr);

        CHECK(polyglue_error_details_create(Status::InternalError, view(""), view(""), view(""), &details) == Status::Ok);
        abi::ErrorDetails* occupied = details;
        CHECK(polyglue_error_details_create(Status::InternalError, view("op"), view("phase"), view("message"), &details) == Status::InvalidArgument && details == occupied);
        polyglue_error_details_destroy(details);
    }

    static void testAllocationFailureKeepsTheStatusAndAllocatesNoDetails() {
        const std::string message(256, 'm');
        abi::Status created = Status::ResourceExhausted;

        for (int failure = 0; created == Status::ResourceExhausted; ++failure) {
            abi::ErrorDetails* details = nullptr;
            allocationsBeforeFailure = failure;
            created = polyglue_error_details_create(Status::ProviderFailed, view(message), view(message), view(message), &details);
            const char* name = polyglue_status_name(Status::ResourceExhausted);
            allocationsBeforeFailure = -1;

            CHECK(std::strcmp(name, "RESOURCE_EXHAUSTED") == 0);
            CHECK(created == Status::Ok || (created == Status::ResourceExhausted && details == nullptr));
            polyglue_error_details_destroy(details);
        }
    }

    // Publishing fills only an empty output, so the innermost failure of nested calls keeps its details.
    static void testPublishFillsOnlyAnEmptyOutput() {
        polyglue_error_details_publish(nullptr, Status::ProviderFailed, view("op"), view("phase"), view("message"));

        abi::ErrorDetails* details = nullptr;
        polyglue_error_details_publish(&details, Status::Ok, view("op"), view("phase"), view("message"));
        CHECK(details == nullptr);

        polyglue_error_details_publish(&details, Status::ProviderFailed, view("demo.Store.load"), view("provider"), view("The disk is gone"));
        abi::ErrorDetails* first = details;
        polyglue_error_details_publish(&details, Status::InternalError, view("demo.Store.save"), view("call"), view("INTERNAL_ERROR"));

        CHECK(details == first && polyglue_error_details_code(details) == Status::ProviderFailed);
        CHECK(equal(polyglue_error_details_operation(details), "demo.Store.load") && equal(polyglue_error_details_phase(details), "provider") && equal(polyglue_error_details_message(details), "The disk is gone"));
        polyglue_error_details_destroy(details);
    }

    // A long message is cut at a UTF-8 boundary and invalid text becomes the status name, so a provider's own text always crosses safely.
    static void testPublishBoundsAndRepairsText() {
        const std::string longMessage = std::string(abi::maxErrorDetailBytes - 1, 'a') + "\xC3\xA9";
        const std::uint8_t invalidUtf8[] = {0xC0, 0x80};
        abi::ErrorDetails* details = nullptr;

        polyglue_error_details_publish(&details, Status::ProviderFailed, view("op"), view("phase"), view(longMessage));
        CHECK(details != nullptr && polyglue_error_details_message(details).size == abi::maxErrorDetailBytes - 1);
        polyglue_error_details_destroy(details);

        details = nullptr;
        polyglue_error_details_publish(&details, Status::ProviderFailed, view("op"), view("phase"), abi::BytesView{invalidUtf8, sizeof(invalidUtf8)});
        CHECK(details != nullptr && equal(polyglue_error_details_message(details), "PROVIDER_FAILED"));
        polyglue_error_details_destroy(details);
    }

    // Failing to allocate the details leaves the output empty, and the caller keeps its own status.
    static void testPublishUnderAllocationFailureLeavesNoDetails() {
        bool published = false;

        for (int failure = 0; !published; ++failure) {
            abi::ErrorDetails* details = nullptr;
            allocationsBeforeFailure = failure;
            polyglue_error_details_publish(&details, Status::ProviderFailed, view("demo.Store.load"), view("provider"), view("The disk is gone"));
            allocationsBeforeFailure = -1;

            published = details != nullptr;
            CHECK(!published || equal(polyglue_error_details_message(details), "The disk is gone"));
            polyglue_error_details_destroy(details);
        }
    }

    // Calls one runtime function with empty arguments, which every fallible function rejects, and one that succeeds must stay silent.
    template <typename... Parameters>
    static void testRuntimeFunction(const char* name, abi::Status(POLYGLUE_CALL* function)(Parameters...)) {
        const auto call = [function](abi::ErrorDetails** details) {
            return [function, details]<typename... Leading>(std::type_identity<std::tuple<Leading...>>) { return function(Leading{}..., details); }(LeadingParameters<Parameters...>{});
        };
        const auto status = call(nullptr);
        abi::ErrorDetails* details = nullptr;

        const auto repeatedStatus = call(&details);

        if (status == Status::Ok || repeatedStatus != status || details == nullptr) {
            std::fprintf(stderr, "%s: returned %s and then %s\n", name, polyglue_status_name(status), polyglue_status_name(repeatedStatus));
        }

        CHECK(status != Status::Ok && repeatedStatus == status);
        CHECK(details != nullptr && polyglue_error_details_code(details) == status);
        CHECK(equal(polyglue_error_details_operation(details), name) && equal(polyglue_error_details_phase(details), "runtime") && polyglue_error_details_message(details).size != 0);

        // Details of an earlier failure stay in place.
        auto* first = details;
        CHECK(call(&details) == status && details == first);
        polyglue_error_details_destroy(details);

        // Failing to allocate the details never changes the status the same call returns without them.
        bool published = false;

        for (int failure = 0; !published; ++failure) {
            allocationsBeforeFailure = failure;
            const auto expected = call(nullptr);
            allocationsBeforeFailure = -1;

            details = nullptr;
            allocationsBeforeFailure = failure;
            const auto repeated = call(&details);
            allocationsBeforeFailure = -1;

            CHECK(repeated == expected);
            published = details != nullptr;
            polyglue_error_details_destroy(details);
        }
    }

    static void POLYGLUE_CALL ignore(void*) noexcept {}

    static void testEveryRuntimeFunctionPublishesDetails() {
        // An object that is still held keeps the attachment of native code from closing, so its close fails like the others.
        static constexpr abi::AbiHeader table{abi::abiVersion, sizeof(abi::AbiHeader)};
        const abi::ProviderDescriptor descriptor{{abi::abiVersion, sizeof(abi::ProviderDescriptor)}, {}, &table, nullptr, ignore};
        abi::Token attachment{};
        abi::Token held{};
        CHECK(polyglue_runtime_attachment(&attachment, nullptr) == Status::Ok);
        CHECK(polyglue_provider_create(attachment, &descriptor, &held, nullptr) == Status::Ok);

        // clang-format off
#define TEST_STATUS(function, member, parameters, arguments) testRuntimeFunction(#function, function);
#define TEST_DIRECT(function, member, parameters, arguments)
#define TEST_VALUE(result, function, member, parameters, arguments)
#define TEST_VOID(function, member, parameters, arguments)
        // clang-format on
        POLYGLUE_BOOTSTRAP_FUNCTIONS(TEST_STATUS, TEST_DIRECT, TEST_VALUE, TEST_VOID)
        testRuntimeFunction("polyglue_provider_enter", polyglue_provider_enter);
        CHECK(polyglue_provider_release(held, nullptr) == Status::Ok && polyglue_runtime_attachment_close(0, nullptr) == Status::Ok);
#undef TEST_STATUS
#undef TEST_DIRECT
#undef TEST_VALUE
#undef TEST_VOID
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
    ErrorDetailsTest::testEveryRuntimeFunctionPublishesDetails();
}
