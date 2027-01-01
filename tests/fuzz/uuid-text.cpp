#include <cctype>
#include <cstddef>
#include <cstdint>
#include <polyglue/uuid.hpp>
#include <string>
#include <string_view>

#include "fuzz-input.hpp"

namespace polyglue::fuzz {

// Parses arbitrary text as a uuid, which must succeed exactly for the canonical 8-4-4-4-12 hex form and print back as its lowercase spelling.
class UuidText {
   public:
    static void check(const std::uint8_t* data, std::size_t size) {
        const std::string_view text(reinterpret_cast<const char*>(data), size);
        const auto parsed = Uuid::parse(text);
        FuzzInput::require(parsed.has_value() == canonical(text), "only the canonical form parses");

        if (!parsed) {
            return;
        }

        std::string lower(text);

        for (auto& character : lower) {
            character = static_cast<char>(std::tolower(static_cast<unsigned char>(character)));
        }

        const auto printed = parsed->string();
        FuzzInput::require(printed == lower, "a uuid prints its lowercase spelling");
        FuzzInput::require(Uuid::parse(printed).has_value(), "the printed form parses again");
    }

   private:
    static bool canonical(std::string_view text) {
        if (text.size() != 36) {
            return false;
        }

        for (std::size_t index = 0; index < text.size(); ++index) {
            const auto character = static_cast<unsigned char>(text[index]);
            const auto dash = index == 8 || index == 13 || index == 18 || index == 23;

            if (dash ? character != '-' : !std::isxdigit(character)) {
                return false;
            }
        }

        return true;
    }
};

}  // namespace polyglue::fuzz

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    polyglue::fuzz::UuidText::check(data, size);
    return 0;
}
