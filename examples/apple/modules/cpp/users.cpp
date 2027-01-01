#include <string>
#include <utility>

#include "cpp-planner.hpp"
#include "cpp-stopwatch.hpp"
#include "cpp-users.hpp"

namespace app::repository::example {

CppUsers::CppUsers(std::shared_ptr<app::domain::Clock> clock) : storedClock(std::move(clock)) {}

app::domain::User CppUsers::find(uint64_t id) {
    return {id, "user" + std::to_string(id)};
}

app::domain::Role CppUsers::save(app::repository::Account account) {
    return account.owner.name.empty() ? app::domain::Role::Member : account.role;
}

polyglue::Result<uint64_t, app::domain::Role> CppUsers::check(app::repository::Account account) {
    if (account.owner.name.empty()) {
        return polyglue::Result<uint64_t, app::domain::Role>::failure(account.role);
    }

    return polyglue::Result<uint64_t, app::domain::Role>::success(account.owner.id);
}

std::vector<app::domain::User> CppUsers::rename(std::vector<app::domain::User> users, std::string suffix) {
    for (auto &user : users) {
        user.name += suffix;
    }

    return users;
}

std::shared_ptr<app::domain::Clock> CppUsers::clock() {
    return storedClock;
}

int64_t CppUsers::stamp() {
    return storedClock->now() + 1;
}

app::domain::Tally<int32_t> CppUsers::visit(app::domain::Tally<int32_t> score) {
    return {score.value, score.visits + 1};
}

app::domain::Tally<app::repository::Account> CppUsers::recount(app::domain::Tally<app::repository::Account> tally) {
    return {tally.value, tally.visits + 1};
}

app::domain::Tally<std::shared_ptr<app::domain::Clock>> CppUsers::relay(app::domain::Tally<std::shared_ptr<app::domain::Clock>> tally) {
    return {tally.value, tally.visits + 1};
}

app::domain::Tally<polyglue::DataRef> CppUsers::stamp(app::domain::Tally<polyglue::DataRef> tally) {
    return {tally.value, tally.visits + 1};
}

std::shared_ptr<app::repository::Stopwatch> CppUsers::stopwatch() {
    return std::make_shared<CppStopwatch>();
}

int64_t CppUsers::elapsed(std::shared_ptr<app::domain::Clock> clock) {
    const auto stopwatch = std::dynamic_pointer_cast<app::repository::Stopwatch>(clock);
    return stopwatch ? stopwatch->elapsed() : -1;
}

std::shared_ptr<app::domain::Clock> CppUsers::rewind(std::shared_ptr<app::domain::Clock> clock) {
    return clock;
}

std::shared_ptr<app::domain::Agenda> CppUsers::planner() {
    return std::make_shared<CppPlanner>();
}

void CppUsers::remember(polyglue::WeakRef<app::domain::Agenda> agenda) {
    storedAgenda = std::move(agenda);
}

polyglue::WeakRef<app::domain::Agenda> CppUsers::recall() {
    return storedAgenda;
}

app::domain::Tally<std::optional<app::repository::Account>> CppUsers::latest(app::domain::Tally<std::vector<app::repository::Account>> history) {
    if (history.value.empty()) {
        return {std::nullopt, history.visits};
    }

    return {history.value.back(), history.visits};
}

}  // namespace app::repository::example

std::shared_ptr<app::repository::Users> app::repository::Users::create(std::shared_ptr<app::domain::Clock> clock) {
    return std::make_shared<app::repository::example::CppUsers>(std::move(clock));
}
