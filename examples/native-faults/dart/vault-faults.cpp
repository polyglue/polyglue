#include <cstdint>
#include <memory>
#include <polyglue/dart/entry.hpp>
#include <polyglue/service-registry.hpp>
#include <vault/Vault.hpp>

#include "cpp-vault.hpp"
#include "fault-injector.hpp"

using vault::sample::FaultInjector;

// The Dart sweep sets the C++ vault in its service slot before its first call, and arms each allocation point of the app binary in turn on the isolate's thread.
extern "C" POLYGLUE_WIRE_API void POLYGLUE_CALL vault_faults_install() {
    polyglue::ServiceRegistry::set<vault::Vault>(std::make_shared<vault::sample::CppVault>("main"));
}

extern "C" POLYGLUE_WIRE_API void POLYGLUE_CALL vault_faults_arm(std::int64_t point) {
    FaultInjector::arm(static_cast<long>(point));
}

extern "C" POLYGLUE_WIRE_API std::int32_t POLYGLUE_CALL vault_faults_disarm() {
    return FaultInjector::disarm() ? 1 : 0;
}

extern "C" POLYGLUE_WIRE_API std::int64_t POLYGLUE_CALL vault_faults_live() {
    return static_cast<std::int64_t>(FaultInjector::live.load());
}

extern "C" POLYGLUE_WIRE_API std::int64_t POLYGLUE_CALL vault_faults_vaults() {
    return static_cast<std::int64_t>(vault::sample::CppVault::live.load());
}

extern "C" POLYGLUE_WIRE_API std::int64_t POLYGLUE_CALL vault_faults_total() {
    return static_cast<std::int64_t>(FaultInjector::total.load());
}

extern "C" POLYGLUE_WIRE_API void POLYGLUE_CALL vault_faults_clear() {
    polyglue::ServiceRegistry::clear<vault::Vault>();
}
