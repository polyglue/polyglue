#ifndef APP_STUDIO_CPP_BRUSH_HPP
#define APP_STUDIO_CPP_BRUSH_HPP

#include <string>

#include "studio.hpp"

namespace app::studio {

// A C++ brush that a Dart caddy keeps and hands back.
class CppBrush final : public Brush {
   public:
    std::string stroke() override {
        return "swish";
    }
};

}  // namespace app::studio

#endif
