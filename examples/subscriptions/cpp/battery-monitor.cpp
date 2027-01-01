#include "cpp-battery-monitor.hpp"

std::shared_ptr<app::subscriptions::BatteryMonitor> app::subscriptions::BatteryMonitor::create() {
    return std::make_shared<CppBatteryMonitor>();
}
