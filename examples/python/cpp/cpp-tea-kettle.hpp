#ifndef ATELIER_CPP_TEA_KETTLE_HPP
#define ATELIER_CPP_TEA_KETTLE_HPP

#include <atelier.hpp>
#include <cstdint>
#include <polyglue/async-completion.hpp>
#include <string>

namespace atelier {

// A tea kettle only C++ makes. Its provider also answers the boiling it inherits from the kettle.
class CppTeaKettle final : public TeaKettle::Provider {
   public:
    void boil(int32_t cups, polyglue::Completion<int32_t> completion) override {
        (void)completion.complete(cups * 2);
    }

    void whistle(polyglue::Completion<std::string> completion) override {
        (void)completion.complete(std::string("on"));
    }

    int32_t spouts() override {
        return 3;
    }
};

}  // namespace atelier

#endif
