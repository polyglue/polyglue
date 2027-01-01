#include <memory>

#include "cpp-counter.hpp"

std::shared_ptr<tally::Counter> tally::Counter::create(std::int32_t start) {
    return std::make_shared<tally::app::CppCounter>(start);
}
