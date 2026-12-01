#include "cpp-timeline.hpp"

#include <memory>

std::shared_ptr<objc_timeline::Timeline> objc_timeline::Timeline::create() {
    return std::make_shared<fixture::CppTimeline>();
}
