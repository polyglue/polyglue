#include <cstdio>
#include <cstdlib>
#include <domain/User.hpp>
#include <domain/UserStatus.hpp>
#include <optional>
#include <repository/auth.hpp>
#include <repository/login_error.hpp>
#include <repository/user_repository.hpp>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

namespace accounts::sample {

// Signs in and works through every repository operation from C++, the way an app's own C++ code calls the generated interfaces.
class AccountsCheck {
   public:
    static void run() {
        const auto auth = accounts::repository::Auth::create();
        const auto signedIn = auth->login("ana", "correct-horse").get();
        expect(signedIn.isSuccess(), "the fictional account signs in");
        const auto& user = signedIn.value();
        expect(user.id == 1 && user.name == "Ana" && user.email == "ana@example.com" && user.loggedIn && user.status == accounts::domain::UserStatus::Active, "the signed in user");
        const auto refused = auth->login("ana", "wrong").get();
        expect(!refused.isSuccess() && refused.error() == accounts::repository::LoginError::InvalidCredentials, "a wrong password is refused");

        const auto repository = accounts::repository::UserRepository::shared();
        repository->deleteAll().get();
        expect(repository->count().get() == 0, "an empty repository");
        const auto saved = repository->save(user).get();
        expect(saved.id == 1 && saved.loggedIn, "the saved user");
        const std::vector<accounts::domain::User> others{accounts::domain::User{2, "Bruno", std::nullopt}, accounts::domain::User{3, "Carla", "carla@example.com", false, accounts::domain::UserStatus::Blocked}};
        expect(repository->saveAll(others).get().size() == 2, "the saved list");
        expect(repository->count().get() == 3, "three users");
        expect(repository->findAll().get().size() == 3, "every user");
        const auto blocked = repository->findByStatus(accounts::domain::UserStatus::Blocked).get();
        expect(blocked.size() == 1 && blocked.front().name == "Carla", "the blocked users");
        const auto bruno = repository->findById(2).get();
        expect(bruno.has_value() && bruno->name == "Bruno" && !bruno->email.has_value() && !bruno->loggedIn && bruno->status == accounts::domain::UserStatus::Active, "a user found by id with its defaults");
        expect(!repository->findById(9).get().has_value(), "a missing user");
        expect(repository->exists(3).get(), "an existing user");
        expect(repository->remove(3).get(), "a removed user");
        expect(!repository->remove(3).get(), "a user removed twice");
        expect(!repository->exists(3).get(), "a removed user is gone");
        repository->deleteAll().get();
        expect(repository->count().get() == 0, "a cleared repository");

        // A thread the app creates calls the same objects, and get() blocks only that thread.
        int64_t counted = -1;
        // clang-format off
        std::thread worker([&repository, &counted] { counted = repository->count().get(); });
        // clang-format on
        worker.join();
        expect(counted == 0, "a count from a worker thread");
    }

   private:
    static void expect(bool condition, const std::string& what) {
        if (!condition) {
            throw std::runtime_error("The check failed: " + what);
        }
    }
};

}  // namespace accounts::sample

int main() {
    try {
        accounts::sample::AccountsCheck::run();
    } catch (const std::exception& error) {
        std::fprintf(stderr, "%s\n", error.what());
        return EXIT_FAILURE;
    }

    std::printf("C++ accounts passed\n");
    return EXIT_SUCCESS;
}
