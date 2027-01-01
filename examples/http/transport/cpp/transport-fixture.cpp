#include <cstdint>
#include <string>
#include <transport/TransportFixture.hpp>
#include <utility>

#include "replacement-scenario.hpp"
#include "transport-scenarios.hpp"

namespace sample::transport {

void TransportFixture::verify(std::int32_t port, polyglue::Completion<std::string> completion) {
    TransportScenarios::run(port).start(std::move(completion));
}

void TransportFixture::replaceDuringFetch(std::int32_t port, polyglue::Completion<void> completion) {
    ReplacementScenario::replace(port).start(std::move(completion));
}

void TransportFixture::fetchText(std::string url, polyglue::Completion<std::string> completion) {
    ReplacementScenario::fetch(std::move(url)).start(std::move(completion));
}

void TransportFixture::finishFetch(polyglue::Completion<std::string> completion) {
    ReplacementScenario::finish().start(std::move(completion));
}

}  // namespace sample::transport
