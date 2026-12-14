#ifndef APP_STUDIO_CPP_BRUSH_HPP
#define APP_STUDIO_CPP_BRUSH_HPP

#include <string>
#include <utility>

#include "studio.hpp"

namespace app::studio {

// A C++ brush that makes its own sound, which Dart keeps and hands back.
class CppBrush final : public Brush {
   public:
    explicit CppBrush(std::string sound) : storedSound(std::move(sound)) {}

    std::string stroke() override {
        return storedSound;
    }

   private:
    std::string storedSound;
};

}  // namespace app::studio

#endif
