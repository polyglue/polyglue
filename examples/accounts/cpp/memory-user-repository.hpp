#ifndef ACCOUNTS_MEMORY_USER_REPOSITORY_HPP
#define ACCOUNTS_MEMORY_USER_REPOSITORY_HPP

#include <cstdint>
#include <domain/User.hpp>
#include <domain/UserStatus.hpp>
#include <map>
#include <mutex>
#include <optional>
#include <polyglue/async.hpp>
#include <repository/user_repository.hpp>
#include <utility>
#include <vector>

namespace accounts::sample {

// Keeps users in memory by id, so every language reads back what any language saved. Each operation answers at once, because there is no slow work to wait for.
class MemoryUserRepository final : public accounts::repository::UserRepository {
   public:
    void findById(int64_t id, polyglue::Completion<std::optional<accounts::domain::User>> completion) override {
        std::optional<accounts::domain::User> found;

        {
            std::lock_guard lock(storedMutex);
            const auto entry = storedUsers.find(id);

            if (entry != storedUsers.end()) {
                found = entry->second;
            }
        }

        (void)completion.complete(std::move(found));
    }

    void findAll(polyglue::Completion<std::vector<accounts::domain::User>> completion) override {
        (void)completion.complete(matching(std::nullopt));
    }

    void findByStatus(accounts::domain::UserStatus status, polyglue::Completion<std::vector<accounts::domain::User>> completion) override {
        (void)completion.complete(matching(status));
    }

    void save(accounts::domain::User user, polyglue::Completion<accounts::domain::User> completion) override {
        {
            std::lock_guard lock(storedMutex);
            storedUsers.insert_or_assign(user.id, user);
        }

        (void)completion.complete(std::move(user));
    }

    void saveAll(std::vector<accounts::domain::User> users, polyglue::Completion<std::vector<accounts::domain::User>> completion) override {
        {
            std::lock_guard lock(storedMutex);

            for (const auto& user : users) {
                storedUsers.insert_or_assign(user.id, user);
            }
        }

        (void)completion.complete(std::move(users));
    }

    void count(polyglue::Completion<int64_t> completion) override {
        int64_t size = 0;

        {
            std::lock_guard lock(storedMutex);
            size = static_cast<int64_t>(storedUsers.size());
        }

        (void)completion.complete(size);
    }

    void exists(int64_t id, polyglue::Completion<bool> completion) override {
        bool found = false;

        {
            std::lock_guard lock(storedMutex);
            found = storedUsers.contains(id);
        }

        (void)completion.complete(found);
    }

    void remove(int64_t id, polyglue::Completion<bool> completion) override {
        bool removed = false;

        {
            std::lock_guard lock(storedMutex);
            removed = storedUsers.erase(id) > 0;
        }

        (void)completion.complete(removed);
    }

    void deleteAll(polyglue::Completion<void> completion) override {
        {
            std::lock_guard lock(storedMutex);
            storedUsers.clear();
        }

        (void)completion.complete();
    }

   private:
    std::vector<accounts::domain::User> matching(std::optional<accounts::domain::UserStatus> status) {
        std::vector<accounts::domain::User> users;
        std::lock_guard lock(storedMutex);

        for (const auto& [id, user] : storedUsers) {
            if (!status.has_value() || user.status == *status) {
                users.push_back(user);
            }
        }

        return users;
    }

    std::mutex storedMutex;
    std::map<int64_t, accounts::domain::User> storedUsers;
};

}  // namespace accounts::sample

#endif
