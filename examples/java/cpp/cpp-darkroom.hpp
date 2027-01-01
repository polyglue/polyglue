#ifndef POLYGLUE_EXAMPLE_CPP_DARKROOM_HPP
#define POLYGLUE_EXAMPLE_CPP_DARKROOM_HPP

#include <algorithm>
#include <cstdint>
#include <ledger/Crowd.hpp>
#include <ledger/Darkroom.hpp>
#include <ledger/Retoucher.hpp>
#include <ledger/Sighting.hpp>
#include <ledger/Snapshot.hpp>
#include <map>
#include <optional>
#include <polyglue/data-ref.hpp>
#include <polyglue/weak-ref.hpp>
#include <span>
#include <string>
#include <utility>
#include <vector>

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

    void remember(polyglue::WeakRef<Darkroom> room) override {
        storedRemembered = std::move(room);
    }

    polyglue::WeakRef<Darkroom> recall() override {
        return storedRemembered;
    }

    // The Java retoucher receives the weak darkroom and answers with one, which C++ locks.
    std::string recognize(std::shared_ptr<Retoucher> retoucher, polyglue::WeakRef<Darkroom> room) override {
        return retoucher->notice(std::move(room)).lock() ? "live" : "gone";
    }

    Sighting resight(Sighting sighting) override {
        sighting.name += "!";
        return sighting;
    }

    // The retoucher picks one darkroom of the sighting and redirects the sighting to it, so weak references cross into Java and back.
    Sighting relaySighting(std::shared_ptr<Retoucher> retoucher, Sighting sighting) override {
        auto picked = retoucher->pickSighted(sighting);
        return retoucher->redirect(std::move(picked), std::move(sighting));
    }

    Crowd regroup(Crowd crowd) override {
        std::reverse(crowd.members.begin(), crowd.members.end());
        return crowd;
    }

    Crowd relayCrowd(std::shared_ptr<Retoucher> retoucher, Crowd crowd) override {
        return retoucher->regroup(std::move(crowd));
    }

    // The Java retoucher reverses the line, keeps the rooms that start with a vowel and names the first darkroom, and C++ answers with the ones it still reaches.
    std::vector<polyglue::WeakRef<Darkroom>> roster(std::shared_ptr<Retoucher> retoucher, std::vector<polyglue::WeakRef<Darkroom>> rooms, std::map<std::string, polyglue::WeakRef<Darkroom>> named) override {
        auto lined = retoucher->line(rooms);
        const auto kept = retoucher->rooms(std::move(named));
        const auto first = retoucher->first(std::move(rooms));
        std::vector<polyglue::WeakRef<Darkroom>> reached;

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

    polyglue::Result<polyglue::WeakRef<Darkroom>, std::string> occupant(std::map<std::string, polyglue::WeakRef<Darkroom>> named, std::string name) override {
        const auto found = named.find(name);

        if (found == named.end() || !found->second.lock()) {
            return polyglue::Result<polyglue::WeakRef<Darkroom>, std::string>::failure(name + " is empty");
        }

        return polyglue::Result<polyglue::WeakRef<Darkroom>, std::string>::success(found->second);
    }

   private:
    polyglue::DataRef storedKept;
    polyglue::WeakRef<Darkroom> storedRemembered;
};

}  // namespace app::ledger

#endif
