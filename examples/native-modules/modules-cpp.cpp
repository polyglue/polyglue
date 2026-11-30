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

namespace {

class Clock final : public app::domain::Clock {
   public:
    int64_t now() override { return 42; }
};

using Updates = decltype(std::declval<repository::Users&>().updates());

class Users final : public repository::Users {
   public:
    explicit Users(pg_token context) : context_(context) {}

    app::domain::User find(uint64_t id) override { return {id, "Bo", true}; }
    app::domain::Role save(repository::Account account) override { return account.owner.active ? app::domain::Role::Admin : app::domain::Role::Member; }
    std::shared_ptr<app::domain::Clock> clock() override { return clock_; }

    // A stream of another module's record type ends at once.
    Updates updates() override {
        auto [producer, source] = polyglue::make_stream<Updates>(context_);
        CHECK(producer.end() == PG_OK);
        return std::move(source);
    }

   private:
    pg_token context_;
    std::shared_ptr<app::domain::Clock> clock_ = std::make_shared<Clock>();
};

}  // namespace

// A C++ caller of the repository module receives the domain module's own C++ types.
int main() {
    pg_token context{};
    pg_token owner{};
    CHECK(pg_context_open(&context) == PG_OK);
    auto implementation = std::unique_ptr<repository::Users>(std::make_unique<Users>(context));
    CHECK(repository::Users::bind(context, implementation, &owner) == PG_OK);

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

    CHECK(pg_provider_release(owner) == PG_OK);
    CHECK(pg_context_close(context) == PG_OK);
    CHECK(pg_context_release(context) == PG_OK);
    std::puts("C++ modules passed");
}
