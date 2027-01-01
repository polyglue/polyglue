#ifndef APP_CREW_CPP_NIGHT_SHIFT_HPP
#define APP_CREW_CPP_NIGHT_SHIFT_HPP

#include <crew/NightShift.hpp>
#include <cstdint>
#include <polyglue/async.hpp>
#include <string>

namespace app::crew::check {

// A shift is synchronous, so the night shift provider is also a shift and answers its hours directly.
class CppNightShift final : public NightShift {
   public:
    int32_t hours() override {
        return 8;
    }

    void clockIn(polyglue::Completion<std::string> completion) override {
        (void)completion.complete(std::string("22:00"));
    }
};

}  // namespace app::crew::check

#endif
