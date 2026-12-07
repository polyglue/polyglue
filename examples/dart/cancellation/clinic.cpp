#include <memory>

#include "cpp-clinic.hpp"

std::shared_ptr<clinic::Clinic> clinic::Clinic::create() {
    return Clinic::wrap(std::make_shared<CppClinic>());
}
