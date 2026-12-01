#include "cpp-catalog.hpp"

#include <memory>

std::shared_ptr<objc_catalog::Catalog> objc_catalog::Catalog::create() {
    return std::make_shared<fixture::CppCatalog>();
}
