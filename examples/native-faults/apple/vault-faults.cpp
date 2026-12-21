#include "vault-faults.h"

#include <memory>
#include <polyglue/service-registry.hpp>

#include "cpp-vault.hpp"
#include "fault-injector.hpp"

using vault::sample::FaultInjector;

// The Swift sweep reaches the fault injector and the vault's service slot through these C functions.
extern "C" void vault_faults_install(void) {
    polyglue::ServiceRegistry::set<vault::Vault>(std::make_shared<vault::sample::CppVault>("main"));
}

extern "C" void vault_faults_arm(int64_t point) {
    FaultInjector::arm(static_cast<long>(point));
}

extern "C" int32_t vault_faults_disarm(void) {
    return FaultInjector::disarm() ? 1 : 0;
}

extern "C" int64_t vault_faults_live(void) {
    return static_cast<int64_t>(FaultInjector::live.load());
}

extern "C" int64_t vault_faults_total(void) {
    return static_cast<int64_t>(FaultInjector::total.load());
}

extern "C" void vault_faults_clear(void) {
    polyglue::ServiceRegistry::clear<vault::Vault>();
}
