#ifndef TELEMETRY_CPP_PROBE_HPP
#define TELEMETRY_CPP_PROBE_HPP

#include <telemetry/Probe.hpp>

#include <string>
#include <utility>

namespace app::telemetry::example {

// A probe that C++ streams as a reference, so the reader keeps the same object.
class CppProbe final : public app::telemetry::Probe {
   public:
    explicit CppProbe(std::string name) : storedName(std::move(name)) {}

    std::string name() override {
        return storedName;
    }

   private:
    std::string storedName;
};

}  // namespace app::telemetry::example

#endif
