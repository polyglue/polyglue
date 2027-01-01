#ifndef TRANSFERS_CHECK_RECEIPT_CPP_HPP
#define TRANSFERS_CHECK_RECEIPT_CPP_HPP

#include <cstdint>
#include <transfers/Receipt.hpp>

namespace transfers::check {

// A receipt with a fixed total, which callbacks receive and return.
class Receipt final : public transfers::Receipt {
   public:
    explicit Receipt(int64_t total) noexcept : storedTotal(total) {}

    int64_t total() override { return storedTotal; }

   private:
    int64_t storedTotal;
};

}  // namespace transfers::check

#endif
