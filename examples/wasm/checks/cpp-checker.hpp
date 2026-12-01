#ifndef CHECKS_CPP_CHECKER_HPP
#define CHECKS_CPP_CHECKER_HPP

#include <polyglue-native.hpp>

#include <algorithm>
#include <string>
#include <vector>

namespace app::checks {

class CppChecker final : public Checker {
   public:
    std::vector<Mode> modes(std::vector<Mode> input) override {
        std::reverse(input.begin(), input.end());
        return input;
    }

    std::vector<Access> access(std::vector<Access> input) override {
        return input;
    }

    ::polyglue::Result<int32_t, Denial> login(std::string user) override {
        if (user == "ana") {
            return ::polyglue::Result<int32_t, Denial>::success(42);
        }

        return ::polyglue::Result<int32_t, Denial>::failure(Denial::Locked);
    }

    ::polyglue::Result<void, Failure> reset(std::string user) override {
        if (user.empty()) {
            return ::polyglue::Result<void, Failure>::failure(Failure{7, "empty user"});
        }

        return ::polyglue::Result<void, Failure>::success();
    }
};

}  // namespace app::checks

#endif
