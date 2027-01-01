#include "cpp-catalog.hpp"

#include <memory>

std::shared_ptr<catalog::Catalog> catalog::Catalog::create() {
    return std::make_shared<fixture::CppCatalog>();
}
