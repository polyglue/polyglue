#ifndef APP_LEDGER_CPP_SCANNER_HPP
#define APP_LEDGER_CPP_SCANNER_HPP

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <ledger/Attachment.hpp>
#include <ledger/Crowd.hpp>
#include <ledger/Refusal.hpp>
#include <ledger/Rental.hpp>
#include <ledger/Scanner.hpp>
#include <ledger/Sighting.hpp>
#include <ledger/Spotter.hpp>
#include <map>
#include <optional>
#include <polyglue/data-ref.hpp>
#include <polyglue/result.hpp>
#include <polyglue/weak-ref.hpp>
#include <span>
#include <string>
#include <utility>
#include <vector>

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

    // Lists the image of an attachment, then the extra image when there is one, all sharing their bytes.
    std::vector<polyglue::DataRef> bundle(Attachment attachment, std::optional<polyglue::DataRef> extra) override {
        std::vector<polyglue::DataRef> images{std::move(attachment.image)};

        if (extra) {
            images.push_back(std::move(*extra));
        }

        return images;
    }

    // Picks one image, or refuses an index past the end as a business result.
    polyglue::Result<polyglue::DataRef, Refusal> pick(std::vector<polyglue::DataRef> images, std::int32_t index) override {
        if (index < 0 || static_cast<std::size_t>(index) >= images.size()) {
            return polyglue::Result<polyglue::DataRef, Refusal>::failure(Refusal::Overdrawn);
        }

        return polyglue::Result<polyglue::DataRef, Refusal>::success(images[static_cast<std::size_t>(index)]);
    }

    // An album that holds the receipt under its own name.
    std::map<std::string, polyglue::DataRef> albumOf(polyglue::DataRef receipt) override {
        return {{"receipt", std::move(receipt)}};
    }

    Rental rent(polyglue::DataRef image, std::int32_t days) override {
        return Rental{RentalPeriod{days}, std::move(image)};
    }

    void remember(polyglue::WeakRef<Scanner> scanner) override {
        storedRemembered = std::move(scanner);
    }

    polyglue::WeakRef<Scanner> recall() override {
        return storedRemembered;
    }

    // The C# spotter receives the weak scanner and answers with one, which C++ locks.
    std::string recognize(std::shared_ptr<Spotter> spotter, polyglue::WeakRef<Scanner> scanner) override {
        return spotter->notice(std::move(scanner)).lock() ? "live" : "gone";
    }

    Sighting resight(Sighting sighting) override {
        sighting.name += "!";
        return sighting;
    }

    // The spotter picks one scanner of the sighting and redirects the sighting to it, so weak references cross into C# and back.
    Sighting relaySighting(std::shared_ptr<Spotter> spotter, Sighting sighting) override {
        auto picked = spotter->pickSighted(sighting);
        return spotter->redirect(std::move(picked), std::move(sighting));
    }

    Crowd regroup(Crowd crowd) override {
        std::reverse(crowd.members.begin(), crowd.members.end());
        return crowd;
    }

    Crowd relayCrowd(std::shared_ptr<Spotter> spotter, Crowd crowd) override {
        return spotter->regroup(std::move(crowd));
    }

    // The C# spotter reverses the line, keeps the rooms that start with a vowel and names the first scanner, and C++ answers with the ones it still reaches.
    std::vector<polyglue::WeakRef<Scanner>> roster(std::shared_ptr<Spotter> spotter, std::vector<polyglue::WeakRef<Scanner>> rooms, std::map<std::string, polyglue::WeakRef<Scanner>> named) override {
        auto lined = spotter->line(rooms);
        const auto kept = spotter->rooms(std::move(named));
        const auto first = spotter->first(std::move(rooms));
        std::vector<polyglue::WeakRef<Scanner>> reached;

        if (first.isSuccess() && first.value().lock()) {
            reached.push_back(first.value());
        }

        for (auto& room : lined) {
            if (room.lock()) {
                reached.push_back(std::move(room));
            }
        }

        for (const auto& [name, room] : kept) {
            if (room.lock()) {
                reached.push_back(room);
            }
        }

        return reached;
    }

    polyglue::Result<polyglue::WeakRef<Scanner>, std::string> occupant(std::map<std::string, polyglue::WeakRef<Scanner>> named, std::string name) override {
        const auto found = named.find(name);

        if (found == named.end() || !found->second.lock()) {
            return polyglue::Result<polyglue::WeakRef<Scanner>, std::string>::failure(name + " is empty");
        }

        return polyglue::Result<polyglue::WeakRef<Scanner>, std::string>::success(found->second);
    }

   private:
    polyglue::DataRef storedKept;
    polyglue::WeakRef<Scanner> storedRemembered;
};

}  // namespace app::ledger

#endif
