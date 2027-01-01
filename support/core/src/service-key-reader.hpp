#ifndef POLYGLUE_SERVICE_KEY_READER_HPP
#define POLYGLUE_SERVICE_KEY_READER_HPP

#include <polyglue/service.h>

#include <cstddef>
#include <new>
#include <polyglue/status.hpp>
#include <string>

#include "service-key.hpp"

namespace polyglue {

// A service identity is a dotted name such as network.HttpClient, made of ASCII letters, digits and underscores.
class ServiceKeyReader {
   public:
    static Status read(const abi::ServiceKey& input, ServiceKey& key) noexcept {
        const auto& identity = input.identity;

        if (identity.data == nullptr || identity.size == 0 || identity.size > abi::maxServiceIdentityBytes || (input.tableSize != 0 && input.tableSize < sizeof(abi::AbiHeader))) {
            return Status::InvalidArgument;
        }

        for (std::uint64_t index = 0; index < identity.size; ++index) {
            if (!accepted(identity.data[index], index == 0)) {
                return Status::InvalidArgument;
            }
        }

        try {
            key.identity.assign(reinterpret_cast<const char*>(identity.data), static_cast<std::size_t>(identity.size));
        } catch (const std::bad_alloc&) {
            return Status::ResourceExhausted;
        }

        key.contract = input.contract;
        key.tableSize = input.tableSize;
        return Status::Ok;
    }

   private:
    static bool accepted(std::uint8_t byte, bool first) noexcept {
        const auto letter = (byte >= 'a' && byte <= 'z') || (byte >= 'A' && byte <= 'Z');
        const auto tail = byte == '_' || byte == '.' || (byte >= '0' && byte <= '9');
        return letter || (!first && tail);
    }
};

}  // namespace polyglue

#endif
