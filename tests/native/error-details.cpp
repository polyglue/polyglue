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

namespace {

thread_local int allocations_before_failure = -1;

#define CHECK(condition)                                                                 \
    do {                                                                                 \
        if (!(condition)) {                                                              \
            std::fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            std::abort();                                                                \
        }                                                                                \
    } while (0)

polyglue_bytes_view view(std::string_view text) {
    return polyglue_bytes_view{reinterpret_cast<const std::uint8_t*>(text.data()), text.size()};
}

bool equal(polyglue_bytes_view actual, std::string_view expected) {
    return actual.size == expected.size() && (expected.empty() || std::memcmp(actual.data, expected.data(), expected.size()) == 0);
}

void test_every_status_has_one_symbolic_name() {
    std::set<std::string> names;

    for (polyglue_status status = POLYGLUE_OK; status <= POLYGLUE_STATUS_LAST; ++status) {
        const char* name = polyglue_status_name(status);
        CHECK(name != nullptr && names.insert(name).second);
    }

    CHECK(std::strcmp(polyglue_status_name(POLYGLUE_NOT_READY), "NOT_READY") == 0);
    CHECK(std::strcmp(polyglue_status_name(POLYGLUE_DEADLINE_EXCEEDED), "DEADLINE_EXCEEDED") == 0);
    CHECK(polyglue_status_name(POLYGLUE_STATUS_LAST + 1) == nullptr);
}

void test_details_copy_code_operation_phase_and_message() {
    const std::string message(128, 'm');
    polyglue_error_details* details = nullptr;
    CHECK(polyglue_error_details_create(POLYGLUE_CONVERSION_FAILED, view("demo.Store.save"), view("argument"), view(message), &details) == POLYGLUE_OK);
    CHECK(details != nullptr && polyglue_error_details_code(details) == POLYGLUE_CONVERSION_FAILED);
    CHECK(equal(polyglue_error_details_operation(details), "demo.Store.save") && equal(polyglue_error_details_phase(details), "argument") && equal(polyglue_error_details_message(details), message));
    polyglue_error_details_destroy(details);
    polyglue_error_details_destroy(nullptr);
}

void test_details_reject_invalid_input_without_output() {
    const std::string long_text(POLYGLUE_MAX_ERROR_DETAIL_BYTES + 1, 'x');
    const std::uint8_t invalid_utf8[] = {0xC0, 0x80};
    const polyglue_bytes_view invalid{invalid_utf8, sizeof(invalid_utf8)};
    const polyglue_bytes_view missing{nullptr, 1};
    polyglue_error_details* details = nullptr;

    CHECK(polyglue_error_details_create(POLYGLUE_OK, view("op"), view("phase"), view("message"), &details) == POLYGLUE_INVALID_ARGUMENT);
    CHECK(polyglue_error_details_create(POLYGLUE_STATUS_LAST + 1, view("op"), view("phase"), view("message"), &details) == POLYGLUE_INVALID_ARGUMENT);
    CHECK(polyglue_error_details_create(POLYGLUE_INTERNAL_ERROR, invalid, view("phase"), view("message"), &details) == POLYGLUE_INVALID_ARGUMENT);
    CHECK(polyglue_error_details_create(POLYGLUE_INTERNAL_ERROR, view("op"), missing, view("message"), &details) == POLYGLUE_INVALID_ARGUMENT);
    CHECK(polyglue_error_details_create(POLYGLUE_INTERNAL_ERROR, view("op"), view("phase"), view(long_text), &details) == POLYGLUE_INVALID_ARGUMENT);
    CHECK(polyglue_error_details_create(POLYGLUE_INTERNAL_ERROR, view("op"), view("phase"), view("message"), nullptr) == POLYGLUE_INVALID_ARGUMENT);
    CHECK(details == nullptr);

    CHECK(polyglue_error_details_create(POLYGLUE_INTERNAL_ERROR, view(""), view(""), view(""), &details) == POLYGLUE_OK);
    polyglue_error_details* occupied = details;
    CHECK(polyglue_error_details_create(POLYGLUE_INTERNAL_ERROR, view("op"), view("phase"), view("message"), &details) == POLYGLUE_INVALID_ARGUMENT && details == occupied);
    polyglue_error_details_destroy(details);
}

void test_allocation_failure_keeps_the_status_and_allocates_no_details() {
    const std::string message(256, 'm');
    polyglue_status created = POLYGLUE_RESOURCE_EXHAUSTED;

    for (int failure = 0; created == POLYGLUE_RESOURCE_EXHAUSTED; ++failure) {
        polyglue_error_details* details = nullptr;
        allocations_before_failure = failure;
        created = polyglue_error_details_create(POLYGLUE_PROVIDER_FAILED, view(message), view(message), view(message), &details);
        const char* name = polyglue_status_name(POLYGLUE_RESOURCE_EXHAUSTED);
        allocations_before_failure = -1;

        CHECK(std::strcmp(name, "RESOURCE_EXHAUSTED") == 0);
        CHECK(created == POLYGLUE_OK || (created == POLYGLUE_RESOURCE_EXHAUSTED && details == nullptr));
        polyglue_error_details_destroy(details);
    }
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
    test_every_status_has_one_symbolic_name();
    test_details_copy_code_operation_phase_and_message();
    test_details_reject_invalid_input_without_output();
    test_allocation_failure_keeps_the_status_and_allocates_no_details();
}
