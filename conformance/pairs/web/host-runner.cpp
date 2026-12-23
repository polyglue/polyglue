#include "host-runner.hpp"

#include <emscripten.h>

#include <utility>

// clang-format off
EM_JS(void, pairs_host_schedule, (), {
    setTimeout(() => _pairs_host_work());
});
// clang-format on

extern "C" EMSCRIPTEN_KEEPALIVE void pairs_host_work() {
    conformance::pairs::HostRunner::shared().work();
}

namespace conformance::pairs {

HostRunner& HostRunner::shared() {
    static HostRunner runner;
    return runner;
}

void HostRunner::post(HostAction action) {
    storedActions.push(std::move(action));
    pairs_host_schedule();
}

void HostRunner::work() {
    if (storedWorking) {
        return;
    }

    storedWorking = true;

    while (!storedActions.empty()) {
        const auto action = std::move(storedActions.front());
        storedActions.pop();
        action.run();
    }

    storedWorking = false;
}

}  // namespace conformance::pairs
