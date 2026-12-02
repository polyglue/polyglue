#include "cpp-account.hpp"

#include <memory>
#include <stdexcept>
#include <vector>

namespace app::checks {

// C++ checks a account implemented in another language: lists of enums and flags and business results cross in both directions.
class AccountVerification {
   public:
    static int32_t run(const std::shared_ptr<Account>& other) {
        const auto modes = other->modes({Mode::On, Mode::Auto});
        const auto access = other->access({Access::Read, Access::Remote});
        const auto accepted = other->login("ana");
        const auto denied = other->login("bob");
        const auto empty = other->reset("");
        const auto reset = other->reset("ana");

        if (modes != std::vector<Mode>{Mode::Auto, Mode::On} || access.size() != 2 || access[1].bits() != Access::Remote.bits()) {
            throw std::runtime_error("lists differ");
        }

        if (!accepted.isSuccess() || accepted.value() != 42 || denied.isSuccess() || denied.error() != Denial::Expired) {
            throw std::runtime_error("login results differ");
        }

        if (empty.isSuccess() || empty.error().code != 9 || empty.error().detail != "no user" || !reset.isSuccess()) {
            throw std::runtime_error("reset results differ");
        }

        return 6;
    }
};

}  // namespace app::checks

std::shared_ptr<app::checks::Account> app::checks::Account::create() {
    return std::make_shared<CppAccount>();
}

int32_t app::checks::Account::verify(std::shared_ptr<Account> other) {
    return AccountVerification::run(other);
}
