#include <emscripten/emscripten.h>

#include <memory>
#include <polyglue/service-registry.hpp>
#include <vault/Vault.hpp>

#include "cpp-vault.hpp"
#include "fault-injector.hpp"

using vault::sample::FaultInjector;

// The JavaScript sweep sets the C++ vault in its service slot before its first call, and arms each allocation point of the WebAssembly instance in turn.
extern "C" EMSCRIPTEN_KEEPALIVE void vault_faults_install() {
    polyglue::ServiceRegistry::set<vault::Vault>(std::make_shared<vault::sample::CppVault>("main"));
}

extern "C" EMSCRIPTEN_KEEPALIVE void vault_faults_arm(long point) {
    FaultInjector::arm(point);
}

extern "C" EMSCRIPTEN_KEEPALIVE int vault_faults_disarm() {
    return FaultInjector::disarm() ? 1 : 0;
}

extern "C" EMSCRIPTEN_KEEPALIVE long vault_faults_live() {
    return FaultInjector::live.load();
}

extern "C" EMSCRIPTEN_KEEPALIVE long vault_faults_total() {
    return FaultInjector::total.load();
}

extern "C" EMSCRIPTEN_KEEPALIVE void vault_faults_clear() {
    polyglue::ServiceRegistry::clear<vault::Vault>();
}
