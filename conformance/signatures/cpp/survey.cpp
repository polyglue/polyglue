#include <memory>
#include <string>
#include <utility>

#include "cpp-survey.hpp"

std::shared_ptr<atlas::Survey> atlas::Survey::create(std::string name) {
    return Survey::wrap(std::make_shared<CppSurvey>(std::move(name)));
}
