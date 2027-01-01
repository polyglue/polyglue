#ifndef APP_JOURNAL_CPP_BOOKCASE_HPP
#define APP_JOURNAL_CPP_BOOKCASE_HPP

#include <cstdint>
#include <journal/Bookcase.hpp>
#include <string>

namespace app::journal {

class CppBookcase final : public Bookcase {
   public:
    std::string label() override {
        return "oak";
    }

    int32_t books() override {
        return 3;
    }
};

}  // namespace app::journal

#endif
