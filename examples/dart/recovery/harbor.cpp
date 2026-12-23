#include <memory>
#include <string>

#include "cpp-boat.hpp"
#include "cpp-harbor.hpp"

std::int32_t harbor::Boat::afloat() {
    return CppBoat::afloat();
}

std::shared_ptr<harbor::Harbor> harbor::Harbor::create() {
    return Harbor::wrap(std::make_shared<CppHarbor>());
}

std::string harbor::Harbor::outcome() {
    return Outcomes::take();
}

std::int32_t harbor::Harbor::producing() {
    return CppHarbor::producing();
}
