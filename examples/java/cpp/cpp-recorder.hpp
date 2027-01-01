#ifndef POLYGLUE_EXAMPLE_JAVA_CPP_RECORDER_HPP
#define POLYGLUE_EXAMPLE_JAVA_CPP_RECORDER_HPP

#include <cstdint>
#include <ledger/Notifier.hpp>
#include <string>
#include <utility>

namespace app::ledger {

// A C++ notifier that keeps the last message, so a check can tell which ledger announced it.
class CppRecorder final : public Notifier {
   public:
    std::int32_t deliver(std::string message) override {
        storedLast = std::move(message);
        return static_cast<std::int32_t>(storedLast.size());
    }

    const std::string& last() const noexcept {
        return storedLast;
    }

   private:
    std::string storedLast;
};

}  // namespace app::ledger

#endif
