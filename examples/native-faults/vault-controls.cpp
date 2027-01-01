#include <cstdint>
#include <memory>
#include <polyglue/service-registry.hpp>

#include "cpp-vault.hpp"
#include "fault-injector.hpp"

#if defined(_WIN32)
#define VAULT_FAULTS_EXPORT __declspec(dllexport)
#else
#define VAULT_FAULTS_EXPORT __attribute__((visibility("default")))
#endif

using vault::sample::FaultInjector;

// The Python and C# sweeps and benchmarks reach the vault's service slot and the fault injector through ctypes and P/Invoke, on the app binary their generated bridge loads.
extern "C" VAULT_FAULTS_EXPORT void vault_faults_install() {
    polyglue::ServiceRegistry::set<vault::Vault>(std::make_shared<vault::sample::CppVault>("main"));
}

extern "C" VAULT_FAULTS_EXPORT void vault_faults_arm(std::int64_t point) {
    FaultInjector::arm(static_cast<long>(point));
}

extern "C" VAULT_FAULTS_EXPORT std::int32_t vault_faults_disarm() {
    return FaultInjector::disarm() ? 1 : 0;
}

extern "C" VAULT_FAULTS_EXPORT std::int64_t vault_faults_live() {
    return static_cast<std::int64_t>(FaultInjector::live.load());
}

extern "C" VAULT_FAULTS_EXPORT std::int64_t vault_faults_total() {
    return static_cast<std::int64_t>(FaultInjector::total.load());
}

extern "C" VAULT_FAULTS_EXPORT void vault_faults_clear() {
    polyglue::ServiceRegistry::clear<vault::Vault>();
}
