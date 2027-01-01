#ifndef POLYGLUE_BRIDGE_CONTRACT_HPP
#define POLYGLUE_BRIDGE_CONTRACT_HPP

#include <polyglue/abi.h>

#include <cstddef>
#include <cstdint>

namespace polyglue::bridge {

// The digest of an interface in the IDL, written as 64 hexadecimal digits. Calls between code of two versions of an interface fail.
struct Contract {
    abi::ContractId id{};

    consteval Contract(const char (&text)[65]) {
        for (std::size_t index = 0; index < 32; ++index) {
            id.digest[index] = static_cast<std::uint8_t>(digit(text[index * 2]) * 16 + digit(text[index * 2 + 1]));
        }
    }

   private:
    static consteval int digit(char character) { return character <= '9' ? character - '0' : character - 'a' + 10; }
};

}  // namespace polyglue::bridge

#endif
