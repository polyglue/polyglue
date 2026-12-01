#include "cpp-checker.hpp"

#include <memory>
#include <stdexcept>
#include <vector>

namespace app::checks {

// C++ checks a checker implemented in another language: lists of enums and flags and business results cross in both directions.
class CheckerVerification {
   public:
    static int32_t run(const std::shared_ptr<Checker>& other) {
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

std::shared_ptr<app::checks::Checker> app::checks::Checker::create() {
    return std::make_shared<CppChecker>();
}

int32_t app::checks::Checker::verify(std::shared_ptr<Checker> other) {
    return CheckerVerification::run(other);
}
