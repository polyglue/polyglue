#ifndef COLLECTIONS_CPP_LISTENER_HPP
#define COLLECTIONS_CPP_LISTENER_HPP

#include <polyglue-native.hpp>

#include <cstdint>

namespace app::collections {

// A C++ listener answers with its base plus the number of points it heard.
class CppListener final : public Listener {
   public:
    explicit CppListener(int32_t base) : storedBase(base) {}

    int32_t heard(Shape shape) override {
        return storedBase + static_cast<int32_t>(shape.points.size());
    }

   private:
    int32_t storedBase;
};

}  // namespace app::collections

#endif
