#include <app/repository/repository.hpp>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
#include <utility>

#define CHECK(condition)                                                                 \
    do {                                                                                 \
        if (!(condition)) {                                                              \
            std::fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            std::abort();                                                                \
        }                                                                                \
    } while (0)

namespace repository::check {

class Clock final : public app::domain::Clock {
   public:
    int64_t now() override { return 42; }
};

using Updates = decltype(std::declval<repository::Users&>().updates());

class Users final : public repository::Users {
   public:
    explicit Users(polyglue_token context) : storedContext(context) {}

    app::domain::User find(uint64_t id) override { return {id, "Bo", true}; }
    app::domain::Role save(repository::Account account) override { return account.owner.active ? app::domain::Role::Admin : app::domain::Role::Member; }
    std::shared_ptr<app::domain::Clock> clock() override { return storedClock; }

    // A stream of another module's record type ends at once.
    Updates updates() override {
        auto [producer, source] = Updates::create(storedContext);
        CHECK(producer.end() == polyglue::Status::Ok);
        return std::move(source);
    }

   private:
    polyglue_token storedContext;
    std::shared_ptr<app::domain::Clock> storedClock = std::make_shared<Clock>();
};

}  // namespace repository::check

using repository::check::Users;

// A C++ caller of the repository module receives the domain module's own C++ types.
int main() {
    polyglue_token context{};
    polyglue_token owner{};
    CHECK(polyglue_context_open(&context) == POLYGLUE_OK);
    auto implementation = std::unique_ptr<repository::Users>(std::make_unique<Users>(context));
    CHECK(repository::Users::bind(context, implementation, &owner) == POLYGLUE_OK);

    {
        const auto users = repository::Users::connect(owner);
        const app::domain::User user = users->find(5);
        CHECK(user.id == 5 && user.name == "Bo" && user.active);
        CHECK(users->save({user, app::domain::Role::Member}) == app::domain::Role::Admin);
        CHECK(users->clock()->now() == 42);
        auto updates = users->updates().subscribe();
        updates.request(1);
        CHECK(!updates.next());
    }

    CHECK(polyglue_provider_release(owner) == POLYGLUE_OK);
    CHECK(polyglue_context_close(context) == POLYGLUE_OK);
    CHECK(polyglue_context_release(context) == POLYGLUE_OK);
    std::puts("C++ modules passed");
}
