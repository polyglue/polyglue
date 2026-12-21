#include <cstdint>
#include <memory>
#include <string>
#include <utility>

#include "cpp-survey.hpp"

std::shared_ptr<atlas::Survey> atlas::Survey::create(std::string name) {
    return Survey::wrap(std::make_shared<CppSurvey>(std::move(name)));
}

// The result depends on every argument, so a swapped or dropped argument changes it.
void atlas::Survey::mark(int32_t state, bool free, std::string operation, polyglue::Completion<int32_t> completion) {
    (void)completion.complete(state * 10 + (free ? 1 : 0) + static_cast<int32_t>(operation.size()) * 1000);
}
