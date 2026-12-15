#include <cstdint>
#include <string>
#include <transport.hpp>
#include <utility>

#include "transport-scenarios.hpp"

namespace sample::transport {

void TransportFixture::verify(std::int32_t port, polyglue::Completion<std::string> completion) {
    TransportScenarios::run(port, std::move(completion));
}

}  // namespace sample::transport
