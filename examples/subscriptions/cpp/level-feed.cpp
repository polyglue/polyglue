#include <algorithm>

#include "cpp-level-feed.hpp"

std::shared_ptr<app::subscriptions::LevelFeed> app::subscriptions::LevelFeed::create(int32_t capacity) {
    return std::make_shared<CppLevelFeed>(static_cast<std::size_t>(std::max(capacity, 1)));
}
