#ifndef ATELIER_CPP_BRUSH_HPP
#define ATELIER_CPP_BRUSH_HPP

#include <atelier/Brush.hpp>
#include <string>

namespace atelier {

// A brush made in C++, which Python calls through its own and its inherited operations.
class CppBrush final : public Brush {
   public:
    std::string name() override { return "sable"; }
    std::string name(bool formal) override { return formal ? "fine sable" : name(); }
    std::string paint(std::string stroke) override { return "sable " + stroke; }
};

}  // namespace atelier

#endif
