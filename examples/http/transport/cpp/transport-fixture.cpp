#include <cstdint>
#include <string>
#include <transport.hpp>
#include <utility>

#include "replacement-scenario.hpp"
#include "transport-scenarios.hpp"

namespace sample::transport {

void TransportFixture::verify(std::int32_t port, polyglue::Completion<std::string> completion) {
    TransportScenarios::run(port, std::move(completion));
}

void TransportFixture::replaceDuringFetch(std::int32_t port, polyglue::Completion<void> completion) {
    ReplacementScenario::replace(port, std::move(completion));
}

void TransportFixture::fetchText(std::string url, polyglue::Completion<std::string> completion) {
    ReplacementScenario::fetch(std::move(url), std::move(completion));
}

void TransportFixture::finishFetch(polyglue::Completion<std::string> completion) {
    ReplacementScenario::finish(std::move(completion));
}

}  // namespace sample::transport
