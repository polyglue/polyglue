#ifndef APP_LEDGER_CPP_STAMP_HPP
#define APP_LEDGER_CPP_STAMP_HPP

#include <ledger/Stamp.hpp>
#include <string>
#include <utility>

namespace app::ledger {

// A C++ stamp with a fixed mark, which callbacks receive and return.
class CppStamp final : public Stamp {
   public:
    explicit CppStamp(std::string mark) : storedMark(std::move(mark)) {}

    std::string mark() override { return storedMark; }

   private:
    std::string storedMark;
};

}  // namespace app::ledger

#endif
