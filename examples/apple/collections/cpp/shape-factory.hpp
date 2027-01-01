#ifndef COLLECTIONS_SHAPE_FACTORY_HPP
#define COLLECTIONS_SHAPE_FACTORY_HPP

#include <collections/Availability.hpp>
#include <collections/Shape.hpp>
#include <collections/Sharing.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace app::collections {

// Builds the shapes the canvas and the archive return, so both carry the same nested lists.
class ShapeFactory {
   public:
    static std::vector<Shape> make(int32_t count) {
        std::vector<Shape> shapes;

        for (int32_t index = 0; index < count; ++index) {
            std::optional<std::vector<Sharing>> grants;

            if (index % 2 == 1) {
                grants = std::vector<Sharing>{Sharing::Read | Sharing::Remote, Sharing::Write};
            }

            shapes.push_back({"shape" + std::to_string(index), {{index, index}, {index + 1, index + 2}}, {{"t", index}}, {Availability::Pending, Availability::Active}, grants});
        }

        return shapes;
    }
};

}  // namespace app::collections

#endif
