#ifndef POLYGLUE_WIRE_MODULE_CONTRACT_HPP
#define POLYGLUE_WIRE_MODULE_CONTRACT_HPP

#include <polyglue/abi.h>

#include <algorithm>
#include <cstdint>
#include <polyglue/bridge/contract.hpp>
#include <polyglue/status.hpp>

namespace polyglue::wire {

// Compares the 32 bytes a language was generated with, so its bindings and a binary of two versions of the IDL never exchange values.
class ModuleContract {
   public:
    ModuleContract() = delete;

    static abi::Status check(const std::uint8_t* digest, const bridge::Contract& expected) noexcept {
        if (digest == nullptr) {
            return Status::InvalidArgument;
        }

        return std::ranges::equal(expected.id.digest, std::ranges::subrange(digest, digest + sizeof(expected.id.digest))) ? Status::Ok : Status::IncompatibleContract;
    }
};

}  // namespace polyglue::wire

#endif
