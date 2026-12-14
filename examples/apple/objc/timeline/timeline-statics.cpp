#include "cpp-timeline.hpp"

#include <cstdint>
#include <memory>
#include <string>

std::shared_ptr<objc_timeline::Timeline> objc_timeline::Timeline::create() {
    return Timeline::wrap(std::make_shared<fixture::CppTimeline>());
}

// Schedules the entry and finishes the operation, or fails it with a message the caller receives.
void objc_timeline::Timeline::schedule(std::string title, std::int32_t minutes, polyglue::Completion<std::string> completion) {
    if (minutes <= 0) {
        (void)completion.fail(polyglue::Status::InvalidArgument, "minutes must be positive");
        return;
    }

    (void)completion.complete(title + " in " + std::to_string(minutes) + " minutes");
}
