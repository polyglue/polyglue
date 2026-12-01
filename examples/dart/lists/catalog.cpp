#include "cpp-catalog.hpp"

std::shared_ptr<app::catalog::Catalog> app::catalog::Catalog::create() {
    return std::make_shared<CppCatalog>();
}
