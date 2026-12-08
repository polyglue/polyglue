#ifndef ATELIER_CPP_DARKROOM_HPP
#define ATELIER_CPP_DARKROOM_HPP

#include <cstdint>
#include <atelier.hpp>
#include <polyglue/data-ref.hpp>
#include <span>
#include <utility>

namespace atelier {

// Reads and writes the bytes Python lends in place, keeps a shared reference to a photo and hands out new zero-filled photos.
class CppDarkroom final : public Darkroom {
   public:
    std::uint32_t checksum(std::span<const std::uint8_t> photo) override {
        std::uint32_t sum = 0;

        for (const auto byte : photo) {
            sum += byte;
        }

        return sum;
    }

    void invert(std::span<std::uint8_t> photo) override {
        for (auto& byte : photo) {
            byte = static_cast<std::uint8_t>(~byte);
        }
    }

    void keep(polyglue::DataRef photo) override {
        storedKept = std::move(photo);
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

}  // namespace atelier

#endif
