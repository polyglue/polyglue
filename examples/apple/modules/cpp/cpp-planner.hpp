#ifndef POLYGLUE_EXAMPLE_CPP_PLANNER_HPP
#define POLYGLUE_EXAMPLE_CPP_PLANNER_HPP

#include <app/repository/repository.hpp>

#include <cstdint>

namespace app::repository::example {

// A planner only C++ makes. Swift calls it through the domain agenda class it subclasses.
class CppPlanner final : public app::repository::Planner {
   public:
    int32_t today() override { return 3; }
    int32_t week() override { return 12; }
};

}  // namespace app::repository::example

#endif
