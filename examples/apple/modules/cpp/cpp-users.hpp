#ifndef POLYGLUE_EXAMPLE_CPP_USERS_HPP
#define POLYGLUE_EXAMPLE_CPP_USERS_HPP

#include <repository/Account.hpp>
#include <repository/Stopwatch.hpp>
#include <repository/Users.hpp>

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace app::repository::example {

// Answers with domain values and keeps the clock it was created with.
class CppUsers final : public app::repository::Users {
   public:
    explicit CppUsers(std::shared_ptr<app::domain::Clock> clock);

    app::domain::User find(uint64_t id) override;
    app::domain::Role save(app::repository::Account account) override;
    polyglue::Result<uint64_t, app::domain::Role> check(app::repository::Account account) override;
    std::vector<app::domain::User> rename(std::vector<app::domain::User> users, std::string suffix) override;
    std::shared_ptr<app::domain::Clock> clock() override;
    int64_t stamp() override;
    app::domain::Tally<int32_t> visit(app::domain::Tally<int32_t> score) override;
    app::domain::Tally<app::repository::Account> recount(app::domain::Tally<app::repository::Account> tally) override;
    app::domain::Tally<std::shared_ptr<app::domain::Clock>> relay(app::domain::Tally<std::shared_ptr<app::domain::Clock>> tally) override;
    app::domain::Tally<polyglue::DataRef> stamp(app::domain::Tally<polyglue::DataRef> tally) override;
    app::domain::Tally<std::optional<app::repository::Account>> latest(app::domain::Tally<std::vector<app::repository::Account>> history) override;
    std::shared_ptr<app::repository::Stopwatch> stopwatch() override;
    int64_t elapsed(std::shared_ptr<app::domain::Clock> clock) override;
    std::shared_ptr<app::domain::Clock> rewind(std::shared_ptr<app::domain::Clock> clock) override;
    std::shared_ptr<app::domain::Agenda> planner() override;
    void remember(polyglue::WeakRef<app::domain::Agenda> agenda) override;
    polyglue::WeakRef<app::domain::Agenda> recall() override;

   private:
    std::shared_ptr<app::domain::Clock> storedClock;
    polyglue::WeakRef<app::domain::Agenda> storedAgenda;
};

}  // namespace app::repository::example

#endif
