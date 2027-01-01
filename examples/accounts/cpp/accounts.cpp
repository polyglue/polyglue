#include <memory>
#include <repository/auth.hpp>
#include <repository/user_repository.hpp>

#include "fixture-auth.hpp"
#include "memory-user-repository.hpp"

std::shared_ptr<accounts::repository::UserRepository> accounts::repository::UserRepository::shared() {
    // C++ initializes a function-local static once, even when several threads call at the same time.
    static const auto instance = std::make_shared<accounts::sample::MemoryUserRepository>();
    return instance;
}

std::shared_ptr<accounts::repository::Auth> accounts::repository::Auth::create() {
    return std::make_shared<accounts::sample::FixtureAuth>();
}
