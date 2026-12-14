#ifndef POLYGLUE_EXAMPLE_CPP_DARKROOM_HPP
#define POLYGLUE_EXAMPLE_CPP_DARKROOM_HPP

#include <cstdint>
#include <map>
#include <optional>
#include <polyglue/data-ref.hpp>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "ledger.hpp"

namespace app::ledger {

// Reads and writes the bytes Java lends in place, keeps a shared reference to a photo and hands out new zero-filled photos.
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

    // The label length plus the photo size, so a check proves both fields of the record crossed.
    std::int64_t measure(Snapshot snapshot) override {
        return static_cast<std::int64_t>(snapshot.label.size() + snapshot.photo.size());
    }

    Snapshot develop(std::string label) override {
        return Snapshot{std::move(label), storedKept};
    }

    // The photo of the snapshot, followed by the extra photo when there is one.
    std::vector<polyglue::DataRef> bundle(Snapshot snapshot, std::optional<polyglue::DataRef> extra) override {
        std::vector<polyglue::DataRef> bundled{std::move(snapshot.photo)};

        if (extra) {
            bundled.push_back(std::move(*extra));
        }

        return bundled;
    }

    // The photo when there is one, or a failure that says it is missing.
    polyglue::Result<polyglue::DataRef, std::string> choosePhoto(std::optional<polyglue::DataRef> photo) override {
        if (!photo) {
            return polyglue::Result<polyglue::DataRef, std::string>::failure("missing");
        }

        return polyglue::Result<polyglue::DataRef, std::string>::success(std::move(*photo));
    }

    // An album that holds the photo under its own name.
    std::map<std::string, polyglue::DataRef> albumOf(polyglue::DataRef photo) override {
        return {{"photo", std::move(photo)}};
    }

   private:
    polyglue::DataRef storedKept;
};

}  // namespace app::ledger

#endif
