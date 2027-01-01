#include <memory>

#include "cpp-festival.hpp"

std::shared_ptr<festival::Festival> festival::Festival::create() {
    return std::make_shared<CppFestival>();
}
