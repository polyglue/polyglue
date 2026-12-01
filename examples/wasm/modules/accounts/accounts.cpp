#include <memory>

#include "cpp-accounts.hpp"

std::shared_ptr<app::accounts::Accounts> app::accounts::Accounts::create() {
    return std::make_shared<CppAccounts>();
}
