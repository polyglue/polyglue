#include <memory>

#include "cpp-referee.hpp"

std::shared_ptr<referee::Referee> referee::Referee::create() {
    return std::make_shared<CppReferee>();
}
