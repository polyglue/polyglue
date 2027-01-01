#ifndef CONFORMANCE_PAIRS_HOST_RUNNER_HPP
#define CONFORMANCE_PAIRS_HOST_RUNNER_HPP

#include <queue>
#include <utility>

#include "host-action.hpp"

namespace conformance::pairs {

// Runs the actions of the hosts one after another from the event loop. An action that waits suspends its WebAssembly stack, and only one stack may be suspended at a time.
class HostRunner {
   public:
    static HostRunner& shared();

    HostRunner(const HostRunner&) = delete;
    HostRunner& operator=(const HostRunner&) = delete;

    void post(HostAction action);

    void work();

   private:
    HostRunner() = default;

    std::queue<HostAction> storedActions;
    bool storedWorking = false;
};

}  // namespace conformance::pairs

#endif
