#ifndef APP_JOURNAL_CPP_SIGNAL_BEACON_HPP
#define APP_JOURNAL_CPP_SIGNAL_BEACON_HPP

#include <cstdint>
#include <journal.hpp>
#include <polyglue/async-completion.hpp>
#include <string>

namespace app::journal {

// A signal beacon only C++ makes. Its provider also answers the shining it inherits from the beacon.
class CppSignalBeacon final : public SignalBeacon::Provider {
   public:
    void shine(int32_t minutes, polyglue::Completion<int32_t> completion) override {
        (void)completion.complete(minutes * 2);
    }

    void blink(polyglue::Completion<std::string> completion) override {
        (void)completion.complete(std::string("on"));
    }

    std::string color() override {
        return "red";
    }
};

}  // namespace app::journal

#endif
