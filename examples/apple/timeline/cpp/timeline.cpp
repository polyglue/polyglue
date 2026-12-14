#include <cstdint>
#include <memory>
#include <polyglue/async-completion.hpp>
#include <string>

#include "cpp-planner.hpp"
#include "cpp-timeline.hpp"

std::shared_ptr<app::timeline::Timeline> app::timeline::Timeline::create() {
    return std::make_shared<CppTimeline>();
}

std::shared_ptr<app::timeline::Planner> app::timeline::Planner::shared() {
    static const auto instance = Planner::wrap(std::make_shared<CppPlanner>());
    return instance;
}

// Sets the reminder and finishes the operation, or fails it with a message the caller receives.
void app::timeline::Planner::remind(std::string note, std::int32_t minutes, polyglue::Completion<std::string> completion) {
    if (minutes <= 0) {
        (void)completion.fail(polyglue::Status::InvalidArgument, "minutes must be positive");
        return;
    }

    (void)completion.complete(note + " in " + std::to_string(minutes) + " minutes");
}
