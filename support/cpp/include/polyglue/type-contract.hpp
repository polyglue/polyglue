#ifndef POLYGLUE_TYPE_CONTRACT_HPP
#define POLYGLUE_TYPE_CONTRACT_HPP

#include <polyglue/abi.h>

#include <cstdint>
#include <string_view>

namespace polyglue::detail {

// Names a C++ type at the C boundary, so a value never reaches code that expects another type.
template <typename T>
class TypeContract {
   private:
    static consteval abi::ContractId digest() {
#if defined(_MSC_VER) && !defined(__clang__)
        constexpr std::string_view name = __FUNCSIG__;
#else
        constexpr std::string_view name = __PRETTY_FUNCTION__;
#endif
        abi::ContractId result{};

        for (std::uint64_t word = 0; word < 4; ++word) {
            std::uint64_t hash = 14695981039346656037ULL + word;

            for (const char character : name) {
                hash = (hash ^ static_cast<std::uint8_t>(character)) * 1099511628211ULL;
            }

            for (std::uint64_t index = 0; index < 8; ++index) {
                result.digest[word * 8 + index] = static_cast<std::uint8_t>(hash >> (index * 8));
            }
        }

        return result;
    }

   public:
    static constexpr abi::ContractId value = digest();
};

}  // namespace polyglue::detail

#endif
