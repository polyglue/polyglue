#include "cpp-catalog.hpp"

std::shared_ptr<app::collections::Catalog> app::collections::Catalog::create() {
    return std::make_shared<CppCatalog>();
}
