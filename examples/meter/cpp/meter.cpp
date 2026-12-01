#include "cpp-meter.hpp"

std::shared_ptr<app::meter::Meter> app::meter::Meter::create() {
    return std::make_shared<CppMeter>();
}
