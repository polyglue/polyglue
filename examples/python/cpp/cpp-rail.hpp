#ifndef ATELIER_CPP_RAIL_HPP
#define ATELIER_CPP_RAIL_HPP

#include <atelier/Rail.hpp>
#include <cstdint>
#include <string>

namespace atelier {

// A rail only C++ makes. It inherits the hanger of the framing module, so Python receives it as a Rail through either module.
class CppRail final : public Rail {
   public:
    std::string hang(std::string title, framing::Mat mat) override { return title + " on a rail of " + std::to_string(mat.width); }
    int32_t capacity() override { return 6; }
};

}  // namespace atelier

#endif
