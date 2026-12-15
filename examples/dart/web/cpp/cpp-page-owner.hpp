#ifndef APP_JOURNAL_CPP_PAGE_OWNER_HPP
#define APP_JOURNAL_CPP_PAGE_OWNER_HPP

#include <journal.hpp>
#include <string>

namespace app::journal {

// The C++ layer of the page. The JavaScript and Dart layers replace it in the shared slot.
class CppPageOwner final : public PageOwner {
   public:
    std::string owner() override {
        return "cpp";
    }
};

}  // namespace app::journal

#endif
