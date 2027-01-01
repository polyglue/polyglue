#ifndef CHECKS_CPP_ACCOUNT_HPP
#define CHECKS_CPP_ACCOUNT_HPP

#include <checks/Account.hpp>
#include <checks/Availability.hpp>
#include <checks/Denial.hpp>
#include <checks/Failure.hpp>
#include <checks/Sharing.hpp>

#include <algorithm>
#include <string>
#include <vector>

namespace app::checks {

class CppAccount final : public Account {
   public:
    std::vector<Availability> availabilities(std::vector<Availability> input) override {
        std::reverse(input.begin(), input.end());
        return input;
    }

    std::vector<Sharing> sharing(std::vector<Sharing> input) override {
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
