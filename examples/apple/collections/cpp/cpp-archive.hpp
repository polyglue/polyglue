#ifndef COLLECTIONS_CPP_ARCHIVE_HPP
#define COLLECTIONS_CPP_ARCHIVE_HPP

#include <collections/Archive.hpp>

#include "shape-factory.hpp"

#include <cstdint>

namespace app::collections {

// The archive completes its async operation with a list of records.
class CppArchive final : public Archive {
   public:
    void later(int32_t count, polyglue::Completion<std::vector<Shape>> completion) override {
        (void)completion.complete(ShapeFactory::make(count));
    }
};

}  // namespace app::collections

#endif
