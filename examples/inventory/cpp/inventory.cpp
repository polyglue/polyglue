#include "cpp-inventory.hpp"

std::shared_ptr<app::inventory::Inventory> app::inventory::Inventory::create() {
    return std::make_shared<CppInventory>();
}
