#include "service-slots.hpp"

#include <algorithm>
#include <utility>

namespace polyglue {

polyglue_status ServiceSlots::claim(const ServiceKey& key, ServiceSlot*& slot) {
    const auto found = slots.find(key.identity);

    if (found != slots.end()) {
        slot = &found->second;
        return compatible(found->second, key);
    }

    slot = &slots.emplace(key.identity, ServiceSlot{key, nullptr, {}}).first->second;
    return POLYGLUE_OK;
}

polyglue_status ServiceSlots::find(const ServiceKey& key, ServiceSlot*& slot) {
    const auto found = slots.find(key.identity);

    if (found == slots.end()) {
        slot = nullptr;
        return POLYGLUE_OK;
    }

    slot = &found->second;
    return compatible(found->second, key);
}

polyglue_status ServiceSlots::resolve(const ServiceKey& key, std::shared_ptr<Provider>& provider) const {
    const auto found = slots.find(key.identity);

    if (found == slots.end() || !found->second.provider) {
        return POLYGLUE_MISSING_SERVICE;
    }

    provider = found->second.provider;
    return POLYGLUE_OK;
}

void ServiceSlots::install(ServiceSlot& slot, std::shared_ptr<Provider> provider, std::vector<std::shared_ptr<Provider>>& displaced, std::vector<std::shared_ptr<ServiceObserver>>& signaled) {
    displaced.reserve(displaced.size() + 1);
    signaled.reserve(signaled.size() + slot.observers.size());
    displaced.push_back(std::exchange(slot.provider, std::move(provider)));
    signal(slot, signaled);
}

void ServiceSlots::clear(ServiceSlot& slot, std::vector<std::shared_ptr<Provider>>& displaced, std::vector<std::shared_ptr<ServiceObserver>>& signaled) {
    if (!slot.provider) {
        return;
    }

    displaced.reserve(displaced.size() + 1);
    signaled.reserve(signaled.size() + slot.observers.size());
    displaced.push_back(std::exchange(slot.provider, nullptr));
    signal(slot, signaled);
}

void ServiceSlots::signal(const ServiceSlot& slot, std::vector<std::shared_ptr<ServiceObserver>>& signaled) {
    for (const auto& observer : slot.observers) {
        if (observer->begin()) {
            signaled.push_back(observer);
        }
    }
}

void ServiceSlots::remove_observer(const std::shared_ptr<ServiceObserver>& observer, Notification& released) {
    observer->close(released);

    for (auto& [identity, slot] : slots) {
        std::erase(slot.observers, observer);
    }
}

// A detached host takes its implementations and its observations with it. Slots it did not set keep their implementation.
void ServiceSlots::remove_host(const Attachment& host, std::vector<std::shared_ptr<Provider>>& displaced, std::vector<std::shared_ptr<ServiceObserver>>& signaled, std::list<Notification>& released) {
    for (auto& [identity, slot] : slots) {
        std::erase_if(slot.observers, [&host, &released](const auto& observer) {
            if (observer->host() != &host) {
                return false;
            }

            observer->close(released.emplace_back());
            return true;
        });

        if (slot.provider && slot.provider->attachment() == &host) {
            clear(slot, displaced, signaled);
        }
    }
}

// One identity names one contract, so a different contract under the same name is an error and never a second service.
polyglue_status ServiceSlots::compatible(const ServiceSlot& slot, const ServiceKey& key) {
    if (!slot.key.same_contract(key)) {
        return POLYGLUE_INCOMPATIBLE_CONTRACT;
    }

    return slot.key.table_size == key.table_size ? POLYGLUE_OK : POLYGLUE_INCOMPATIBLE_ABI;
}

}  // namespace polyglue
