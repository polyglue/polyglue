#include <polyglue/list.h>
#include <polyglue/value.h>

#include <cstddef>
#include <cstdint>

#include "fuzz-input.hpp"
#include "list-elements.hpp"
#include "runtime-scope.hpp"

namespace polyglue::fuzz {

// Copies lists of text and bytes, plus kinds the list copy does not take, and requires an accepted list to read back element by element.
class ValueLists {
   public:
    static void check(const std::uint8_t* data, std::size_t size) {
        FuzzInput input(data, size);
        const polyglue_list_kind kind = 13 + input.byte() % 4;
        const ListElements elements(input);
        const auto validated = polyglue_list_validate(kind, elements.view(), nullptr);
        polyglue_token owner{};
        const auto copied = polyglue_list_copy(RuntimeScope::context(), kind, elements.view(), &owner, nullptr);
        FuzzInput::require(copied == validated, "a copy accepts exactly what validation accepts");

        if (copied != POLYGLUE_OK) {
            FuzzInput::require(owner.ticket == 0, "a rejected copy publishes nothing");
            return;
        }

        Expected expected{&elements, false};
        FuzzInput::require(polyglue_list_read(owner, kind, compare, &expected, nullptr) == POLYGLUE_OK && expected.matched, "the list reads back unchanged");
        FuzzInput::require(polyglue_value_release(owner, nullptr) == POLYGLUE_OK, "the list releases once");
    }

   private:
    struct Expected {
        const ListElements* elements;
        bool matched;
    };

    static polyglue_status POLYGLUE_CALL compare(void* cookie, const polyglue_list_access* access) {
        auto& expected = *static_cast<Expected*>(cookie);
        expected.matched = expected.elements->matches(access);
        return POLYGLUE_OK;
    }
};

}  // namespace polyglue::fuzz

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    polyglue::fuzz::ValueLists::check(data, size);
    return 0;
}
