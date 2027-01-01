#ifndef APP_ADVANCED_CPP_STORM_LANTERN_HPP
#define APP_ADVANCED_CPP_STORM_LANTERN_HPP

#include <advanced/StormLantern.hpp>
#include <cstdint>
#include <polyglue/async.hpp>
#include <string>

namespace app::advanced::fixture {

// A storm lantern only C++ makes. Its provider also answers the lighting it inherits from the lantern.
class CppStormLantern final : public StormLantern {
   public:
    void light(int32_t minutes, polyglue::Completion<int32_t> completion) override {
        (void)completion.complete(minutes * 2);
    }

    void light(int32_t minutes, bool dimmed, polyglue::Completion<int32_t> completion) override {
        (void)completion.complete(dimmed ? minutes : minutes * 2);
    }

    void flash(polyglue::Completion<std::string> completion) override {
        (void)completion.complete(std::string("on"));
    }

    int32_t fuel() override {
        return 3;
    }
};

}  // namespace app::advanced::fixture

#endif
