#ifndef POLYGLUE_SERVICE_TABLE_HPP
#define POLYGLUE_SERVICE_TABLE_HPP

#include <polyglue/abi.h>

#include <cstdint>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include "attachment.hpp"
#include "provider.hpp"
#include "service-entry.hpp"
#include "service-key.hpp"
#include "service-stack.hpp"

namespace polyglue {

// The runtime lock guards every registry operation. Displaced providers are handed back so their release runs after the lock.
class ServiceTable {
   public:
    ServiceTable(std::uint64_t context, bool primary) noexcept;

    ServiceTable(const ServiceTable&) = delete;
    ServiceTable& operator=(const ServiceTable&) = delete;

    std::uint64_t context() const noexcept;
    bool primary() const noexcept;
    bool closed() const noexcept;

    polyglue_status install(const ServiceKey& key, ServiceEntry entry, std::uint32_t policy, std::vector<std::shared_ptr<Provider>>& displaced);
    void remove(std::uint64_t entry, std::vector<std::shared_ptr<Provider>>& displaced);
    void remove_attachment(const Attachment* attachment, std::vector<std::shared_ptr<Provider>>& displaced);
    void close(std::vector<std::shared_ptr<Provider>>& displaced);
    polyglue_status resolve(const ServiceKey& key, std::shared_ptr<Provider>& provider) const;
    polyglue_status contains(const ServiceKey& key, bool& present) const;

   private:
    polyglue_status compatible(const ServiceKey& key) const;
    void prune();

    const std::uint64_t stored_context;
    const bool stored_primary;
    bool stored_closed = false;
    std::unordered_map<std::string, ServiceStack> stacks;
};

}  // namespace polyglue

#endif
