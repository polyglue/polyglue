#ifndef APP_JOURNAL_CPP_SPYGLASS_HPP
#define APP_JOURNAL_CPP_SPYGLASS_HPP

#include <cstdint>
#include <journal/Spyglass.hpp>

namespace app::journal {

// A spyglass only C++ makes. Dart calls it through the atlas lens it inherits and casts it back.
class CppSpyglass final : public Spyglass {
   public:
    int32_t zoom() override {
        return 8;
    }

    int32_t reach() override {
        return 400;
    }
};

}  // namespace app::journal

#endif
