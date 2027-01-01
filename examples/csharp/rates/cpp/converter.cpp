#include <memory>
#include <rates/Converter.hpp>

#include "cpp-converter.hpp"

std::shared_ptr<app::rates::Converter> app::rates::Converter::create() {
    return std::make_shared<CppConverter>();
}
