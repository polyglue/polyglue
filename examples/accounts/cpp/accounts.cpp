#include <memory>

#include "fixture-auth.hpp"
#include "memory-user-repository.hpp"
#include "repository.hpp"

std::shared_ptr<accounts::repository::UserRepository> accounts::repository::UserRepository::shared() {
    // C++ initializes a function-local static once, even when several threads call at the same time.
    static const auto instance = UserRepository::wrap(std::make_shared<accounts::sample::MemoryUserRepository>());
    return instance;
}

std::shared_ptr<accounts::repository::Auth> accounts::repository::Auth::create() {
    return Auth::wrap(std::make_shared<accounts::sample::FixtureAuth>());
}
