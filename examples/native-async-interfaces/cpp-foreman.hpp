#ifndef APP_CREW_CPP_FOREMAN_HPP
#define APP_CREW_CPP_FOREMAN_HPP

#include <cstdint>
#include <polyglue/async-completion.hpp>
#include <string>

#include "crew.hpp"

namespace app::crew::check {

// A foreman runs like any worker, which its provider inherits, and also plans asynchronously and reports the crew size at once.
class CppForeman final : public Foreman::Provider {
   public:
    void run(int32_t n, polyglue::Completion<int32_t> completion) override {
        (void)completion.complete(n * 3);
    }

    int32_t calls() override {
        return 0;
    }

    void plan(int32_t days, polyglue::Completion<std::string> completion) override {
        (void)completion.complete(std::to_string(days) + " days");
    }

    int32_t crewSize() override {
        return 6;
    }
};

}  // namespace app::crew::check

#endif
