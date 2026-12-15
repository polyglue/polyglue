#ifndef POLYGLUE_EXAMPLE_CPP_STOPWATCH_HPP
#define POLYGLUE_EXAMPLE_CPP_STOPWATCH_HPP

#include <app/repository/repository.hpp>

#include <cstdint>

namespace app::repository::example {

// A stopwatch only C++ makes. It inherits the domain clock, so Swift can receive it as a clock and cast it back.
class CppStopwatch final : public app::repository::Stopwatch {
   public:
    int64_t now() override { return 50; }
    int64_t elapsed() override { return 5; }
};

}  // namespace app::repository::example

#endif
