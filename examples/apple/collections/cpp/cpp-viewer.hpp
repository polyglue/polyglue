#ifndef COLLECTIONS_CPP_VIEWER_HPP
#define COLLECTIONS_CPP_VIEWER_HPP

#include <collections/Shape.hpp>
#include <collections/Viewer.hpp>

#include <cstdint>

namespace app::collections {

// A C++ viewer answers with its base plus the number of points it heard.
class CppViewer final : public Viewer {
   public:
    explicit CppViewer(int32_t base) : storedBase(base) {}

    int32_t heard(Shape shape) override {
        return storedBase + static_cast<int32_t>(shape.points.size());
    }

   private:
    int32_t storedBase;
};

}  // namespace app::collections

#endif
