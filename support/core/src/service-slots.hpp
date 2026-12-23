#ifndef POLYGLUE_SERVICE_SLOTS_HPP
#define POLYGLUE_SERVICE_SLOTS_HPP

#include <polyglue/abi.h>

#include <memory>
#include <polyglue/status.hpp>
#include <string>
#include <unordered_map>
#include <vector>

#include "attachment.hpp"
#include "notification.hpp"
#include "provider.hpp"
#include "service-key.hpp"
#include "service-observer.hpp"
#include "service-slot.hpp"

namespace polyglue {

// The runtime lock guards every call. Released providers and notifications are handed back so they are destroyed after the lock, and observers to signal are returned already marked as running.
class ServiceSlots {
   public:
    Status claim(const ServiceKey& key, ServiceSlot*& slot);
    Status find(const ServiceKey& key, ServiceSlot*& slot);
    Status resolve(const ServiceKey& key, std::shared_ptr<Provider>& provider) const;
    void install(ServiceSlot& slot, std::shared_ptr<Provider> provider, std::vector<std::shared_ptr<Provider>>& displaced, std::vector<std::shared_ptr<ServiceObserver>>& signaled);
    void clear(ServiceSlot& slot, std::vector<std::shared_ptr<Provider>>& displaced, std::vector<std::shared_ptr<ServiceObserver>>& signaled);
    void signal(const ServiceSlot& slot, std::vector<std::shared_ptr<ServiceObserver>>& signaled);
    void removeObserver(const std::shared_ptr<ServiceObserver>& observer, Notification& released);
    void reserveHost(const Attachment& host, std::vector<std::shared_ptr<Provider>>& displaced, std::vector<std::shared_ptr<ServiceObserver>>& signaled, std::vector<Notification>& released) const;
    void removeHost(const Attachment& host, std::vector<std::shared_ptr<Provider>>& displaced, std::vector<std::shared_ptr<ServiceObserver>>& signaled, std::vector<Notification>& released);

   private:
    static Status compatible(const ServiceSlot& slot, const ServiceKey& key);

    std::unordered_map<std::string, ServiceSlot> slots;
};

}  // namespace polyglue

#endif
