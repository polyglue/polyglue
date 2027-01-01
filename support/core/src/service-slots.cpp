#include "service-slots.hpp"

#include <algorithm>
#include <cstddef>
#include <utility>

namespace polyglue {

Status ServiceSlots::claim(const ServiceKey& key, ServiceSlot*& slot) {
    const auto found = slots.find(key.identity);

    if (found != slots.end()) {
        slot = &found->second;
        const auto status = compatible(found->second, key);

        // The first caller that knows the contract completes a slot C opened by name.
        if (status == Status::Ok && slot->key.named()) {
            slot->key = key;
        }

        return status;
    }

    slot = &slots.emplace(key.identity, ServiceSlot{key, nullptr}).first->second;
    return Status::Ok;
}

Status ServiceSlots::find(const ServiceKey& key, ServiceSlot*& slot) {
    const auto found = slots.find(key.identity);

    if (found == slots.end()) {
        slot = nullptr;
        return Status::Ok;
    }

    slot = &found->second;
    return compatible(found->second, key);
}

Status ServiceSlots::resolve(const ServiceKey& key, std::shared_ptr<Provider>& provider) const {
    const auto found = slots.find(key.identity);

    if (found == slots.end() || !found->second.provider) {
        return Status::MissingService;
    }

    provider = found->second.provider;
    return Status::Ok;
}

void ServiceSlots::install(ServiceSlot& slot, std::shared_ptr<Provider> provider, std::vector<std::shared_ptr<Provider>>& displaced) {
    displaced.reserve(displaced.size() + 1);
    displaced.push_back(std::exchange(slot.provider, std::move(provider)));
}

void ServiceSlots::clear(ServiceSlot& slot, std::vector<std::shared_ptr<Provider>>& displaced) {
    if (!slot.provider) {
        return;
    }

    displaced.reserve(displaced.size() + 1);
    displaced.push_back(std::exchange(slot.provider, nullptr));
}

void ServiceSlots::reserveHost(const Attachment& host, std::vector<std::shared_ptr<Provider>>& displaced) const {
    const auto providers = std::count_if(slots.begin(), slots.end(), [&host](const auto& entry) { return entry.second.provider && entry.second.provider->attachment() == &host; });
    displaced.reserve(displaced.size() + static_cast<std::size_t>(providers));
}

// A detached host takes its implementations with it. Slots it did not set keep their implementation. The caller reserved the space, so a detach never fails halfway.
void ServiceSlots::removeHost(const Attachment& host, std::vector<std::shared_ptr<Provider>>& displaced) {
    for (auto& [identity, slot] : slots) {
        if (slot.provider && slot.provider->attachment() == &host) {
            clear(slot, displaced);
        }
    }
}

// One identity names one contract, so a different contract under the same name is an error and never a second service.
Status ServiceSlots::compatible(const ServiceSlot& slot, const ServiceKey& key) {
    if (slot.key.agrees(key)) {
        return Status::Ok;
    }

    return slot.key.sameContract(key) ? Status::IncompatibleAbi : Status::IncompatibleContract;
}

}  // namespace polyglue
