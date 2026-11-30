#include "service-table.hpp"

#include <polyglue/registry.h>

#include <algorithm>
#include <utility>

namespace polyglue {

ServiceTable::ServiceTable(std::uint64_t context, bool primary) noexcept : stored_context(context), stored_primary(primary) {}

std::uint64_t ServiceTable::context() const noexcept {
    return stored_context;
}

bool ServiceTable::primary() const noexcept {
    return stored_primary;
}

bool ServiceTable::closed() const noexcept {
    return stored_closed;
}

polyglue_status ServiceTable::install(const ServiceKey& key, ServiceEntry entry, std::uint32_t policy, std::vector<std::shared_ptr<Provider>>& displaced) {
    const auto status = compatible(key);

    if (status != POLYGLUE_OK) {
        return status;
    }

    const auto found = stacks.find(key.identity);

    if (found == stacks.end()) {
        stacks.emplace(key.identity, ServiceStack{key, std::vector<ServiceEntry>{std::move(entry)}});
        return POLYGLUE_OK;
    }

    auto& entries = found->second.entries;

    if (policy == POLYGLUE_REGISTRATION_REJECT) {
        return POLYGLUE_DUPLICATE_REGISTRATION;
    }

    if (policy == POLYGLUE_REGISTRATION_SCOPED_OVERRIDE) {
        entries.push_back(std::move(entry));
        return POLYGLUE_OK;
    }

    // Every allocation happens before the stack changes, so a failed replacement leaves it intact.
    displaced.reserve(displaced.size() + entries.size());
    std::vector<ServiceEntry> replacement{std::move(entry)};

    for (auto& replaced : entries) {
        displaced.push_back(std::move(replaced.provider));
    }

    entries = std::move(replacement);
    return POLYGLUE_OK;
}

void ServiceTable::remove(std::uint64_t entry, std::vector<std::shared_ptr<Provider>>& displaced) {
    for (auto& [identity, stack] : stacks) {
        const auto found = std::find_if(stack.entries.begin(), stack.entries.end(), [entry](const ServiceEntry& candidate) { return candidate.id == entry; });

        if (found == stack.entries.end()) {
            continue;
        }

        displaced.push_back(std::move(found->provider));
        stack.entries.erase(found);
        prune();
        return;
    }
}

void ServiceTable::remove_attachment(const Attachment* attachment, std::vector<std::shared_ptr<Provider>>& displaced) {
    const auto departing = [attachment](const ServiceEntry& candidate) { return candidate.owner.get() == attachment || candidate.provider->attachment() == attachment; };
    std::size_t count = 0;

    for (const auto& [identity, stack] : stacks) {
        count += static_cast<std::size_t>(std::count_if(stack.entries.begin(), stack.entries.end(), departing));
    }

    displaced.reserve(displaced.size() + count);

    for (auto& [identity, stack] : stacks) {
        const auto first = std::stable_partition(stack.entries.begin(), stack.entries.end(), [&departing](const ServiceEntry& candidate) { return !departing(candidate); });

        for (auto removed = first; removed != stack.entries.end(); ++removed) {
            displaced.push_back(std::move(removed->provider));
        }

        stack.entries.erase(first, stack.entries.end());
    }

    prune();
}

void ServiceTable::close(std::vector<std::shared_ptr<Provider>>& displaced) {
    std::size_t count = 0;

    for (const auto& [identity, stack] : stacks) {
        count += stack.entries.size();
    }

    displaced.reserve(displaced.size() + count);

    for (auto& [identity, stack] : stacks) {
        for (auto& removed : stack.entries) {
            displaced.push_back(std::move(removed.provider));
        }
    }

    stacks.clear();
    stored_closed = true;
}

polyglue_status ServiceTable::resolve(const ServiceKey& key, std::shared_ptr<Provider>& provider) const {
    if (stored_closed) {
        return POLYGLUE_CLOSED_REGISTRY;
    }

    const auto status = compatible(key);

    if (status != POLYGLUE_OK) {
        return status;
    }

    const auto found = stacks.find(key.identity);

    if (found == stacks.end()) {
        return POLYGLUE_MISSING_SERVICE;
    }

    provider = found->second.entries.back().provider;
    return POLYGLUE_OK;
}

polyglue_status ServiceTable::contains(const ServiceKey& key, bool& present) const {
    if (stored_closed) {
        return POLYGLUE_CLOSED_REGISTRY;
    }

    const auto status = compatible(key);

    if (status != POLYGLUE_OK) {
        return status;
    }

    present = stacks.contains(key.identity);
    return POLYGLUE_OK;
}

// One identity names one contract in a registry, so a different contract under a live name is an error and never a second service.
polyglue_status ServiceTable::compatible(const ServiceKey& key) const {
    const auto found = stacks.find(key.identity);

    if (found == stacks.end()) {
        return POLYGLUE_OK;
    }

    if (!found->second.key.same_contract(key)) {
        return POLYGLUE_INCOMPATIBLE_CONTRACT;
    }

    return found->second.key.table_size == key.table_size ? POLYGLUE_OK : POLYGLUE_INCOMPATIBLE_ABI;
}

void ServiceTable::prune() {
    std::erase_if(stacks, [](const auto& item) { return item.second.entries.empty(); });
}

}  // namespace polyglue
