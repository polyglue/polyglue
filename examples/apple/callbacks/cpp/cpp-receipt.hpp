#ifndef POLYGLUE_EXAMPLE_CPP_RECEIPT_HPP
#define POLYGLUE_EXAMPLE_CPP_RECEIPT_HPP

#include <callbacks/Receipt.hpp>
#include <cstdint>

namespace app::callbacks::example {

// A receipt with a fixed total, which callbacks receive and return.
class CppReceipt final : public app::callbacks::Receipt {
   public:
    explicit CppReceipt(int64_t total) noexcept : storedTotal(total) {}

    int64_t total() override { return storedTotal; }

   private:
    int64_t storedTotal;
};

}  // namespace app::callbacks::example

#endif
