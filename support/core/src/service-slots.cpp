#include "service-slots.hpp"

#include <algorithm>
#include <cstddef>
#include <utility>

namespace polyglue {

Status ServiceSlots::claim(const ServiceKey& key, ServiceSlot*& slot) {
    const auto found = slots.find(key.identity);

    if (found != slots.end()) {
        slot = &found->second;
        return compatible(found->second, key);
    }

    slot = &slots.emplace(key.identity, ServiceSlot{key, nullptr, {}}).first->second;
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

// An observer marked as running must reach its dispatch, so the space for it exists before the first mark.
void ServiceSlots::signal(const ServiceSlot& slot, std::vector<std::shared_ptr<ServiceObserver>>& signaled) {
    signaled.reserve(signaled.size() + slot.observers.size());

    for (const auto& observer : slot.observers) {
        if (observer->begin()) {
            signaled.push_back(observer);
        }
    }
}

void ServiceSlots::removeObserver(const std::shared_ptr<ServiceObserver>& observer, Notification& released) {
    observer->close(released);

    for (auto& [identity, slot] : slots) {
        std::erase(slot.observers, observer);
    }
}

void ServiceSlots::reserveHost(const Attachment& host, std::vector<std::shared_ptr<Provider>>& displaced, std::vector<std::shared_ptr<ServiceObserver>>& signaled, std::vector<Notification>& released) const {
    std::size_t providers = 0;
    std::size_t observers = 0;
    std::size_t notifications = 0;

    for (const auto& [identity, slot] : slots) {
        notifications += static_cast<std::size_t>(std::count_if(slot.observers.begin(), slot.observers.end(), [&host](const auto& observer) { return observer->host() == &host; }));

        if (slot.provider && slot.provider->attachment() == &host) {
            ++providers;
            observers += slot.observers.size();
        }
    }

    displaced.reserve(displaced.size() + providers);
    signaled.reserve(signaled.size() + observers);
    released.reserve(released.size() + notifications);
}

// A detached host takes its implementations and its observations with it. Slots it did not set keep their implementation. The caller reserved the space, so a detach never fails halfway.
void ServiceSlots::removeHost(const Attachment& host, std::vector<std::shared_ptr<Provider>>& displaced, std::vector<std::shared_ptr<ServiceObserver>>& signaled, std::vector<Notification>& released) {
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
Status ServiceSlots::compatible(const ServiceSlot& slot, const ServiceKey& key) {
    if (!slot.key.sameContract(key)) {
        return Status::IncompatibleContract;
    }

    return slot.key.tableSize == key.tableSize ? Status::Ok : Status::IncompatibleAbi;
}

}  // namespace polyglue
