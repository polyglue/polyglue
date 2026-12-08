#ifndef APP_LEDGER_CPP_SCANNER_HPP
#define APP_LEDGER_CPP_SCANNER_HPP

#include <cstdint>
#include <ledger.hpp>
#include <polyglue/data-ref.hpp>
#include <span>
#include <utility>

namespace app::ledger {

// Reads and writes the bytes C# lends in place, keeps a shared reference to a receipt and hands out new zero-filled receipts.
class CppScanner final : public Scanner {
   public:
    std::uint32_t checksum(std::span<const std::uint8_t> receipt) override {
        std::uint32_t sum = 0;

        for (const auto byte : receipt) {
            sum += byte;
        }

        return sum;
    }

    void invert(std::span<std::uint8_t> receipt) override {
        for (auto& byte : receipt) {
            byte = static_cast<std::uint8_t>(~byte);
        }
    }

    void keep(polyglue::DataRef receipt) override {
        storedKept = std::move(receipt);
    }

    polyglue::DataRef kept() override {
        return storedKept;
    }

    polyglue::DataRef blank(std::int32_t size) override {
        return polyglue::DataRef::allocate(static_cast<std::uint64_t>(size));
    }

   private:
    polyglue::DataRef storedKept;
};

}  // namespace app::ledger

#endif
