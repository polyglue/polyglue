#ifndef POLYGLUE_SERVICE_KEY_HPP
#define POLYGLUE_SERVICE_KEY_HPP

#include <polyglue/abi.h>

#include <algorithm>
#include <cstdint>
#include <iterator>
#include <string>

namespace polyglue {

struct ServiceKey {
    std::string identity;
    abi::ContractId contract{};
    std::uint32_t tableSize = 0;

    // C names a service without its contract, which the call through it checks.
    bool named() const noexcept { return tableSize == 0; }

    // One identity names one contract, so two known contracts must agree.
    bool agrees(const ServiceKey& other) const noexcept { return named() || other.named() || (sameContract(other) && tableSize == other.tableSize); }

    bool sameContract(const ServiceKey& other) const noexcept {
        return std::equal(std::begin(contract.digest), std::end(contract.digest), std::begin(other.contract.digest));
    }
};

}  // namespace polyglue

#endif
