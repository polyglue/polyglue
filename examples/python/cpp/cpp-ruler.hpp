#ifndef ATELIER_CPP_RULER_HPP
#define ATELIER_CPP_RULER_HPP

#include <atelier/Ruler.hpp>
#include <cstdint>
#include <string>

namespace atelier {

// A ruler only C++ makes. Python receives it as a Tool and finds its Ruler operations.
class CppRuler final : public Ruler {
   public:
    std::string name() override { return "ruler"; }
    int32_t length() override { return 30; }
};

}  // namespace atelier

#endif
