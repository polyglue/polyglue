#ifndef POLYGLUE_EXAMPLE_CPP_READING_LAMP_HPP
#define POLYGLUE_EXAMPLE_CPP_READING_LAMP_HPP

#include <bookclub/ReadingLamp.hpp>
#include <cstdint>

namespace app::bookclub {

// A reading lamp only C++ makes. Dart calls it through the shelf lamp it inherits.
class CppReadingLamp final : public ReadingLamp {
   public:
    int32_t lumens() override { return 90; }
    int32_t warmth() override { return 220; }
};

}  // namespace app::bookclub

#endif
