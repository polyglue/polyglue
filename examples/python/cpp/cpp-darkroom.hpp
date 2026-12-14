#ifndef ATELIER_CPP_DARKROOM_HPP
#define ATELIER_CPP_DARKROOM_HPP

#include <atelier.hpp>
#include <cstdint>
#include <optional>
#include <polyglue/data-ref.hpp>
#include <span>
#include <utility>
#include <vector>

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

    // The photo of the proof, followed by the extra photo when there is one.
    std::vector<polyglue::DataRef> bundle(Proof proof, std::optional<polyglue::DataRef> extra) override {
        std::vector<polyglue::DataRef> bundled{std::move(proof.photo)};

        if (extra) {
            bundled.push_back(std::move(*extra));
        }

        return bundled;
    }

   private:
    polyglue::DataRef storedKept;
};

}  // namespace atelier

#endif
