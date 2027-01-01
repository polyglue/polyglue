#include "cpp-level-meter.hpp"

std::shared_ptr<app::subscriptions::LevelMeter> app::subscriptions::LevelMeter::create() {
    return std::make_shared<CppLevelMeter>();
}
