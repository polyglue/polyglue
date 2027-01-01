#ifndef APP_ADVANCED_CPP_DARKROOM_HPP
#define APP_ADVANCED_CPP_DARKROOM_HPP

#include <advanced/Crowd.hpp>
#include <advanced/Darkroom.hpp>
#include <advanced/Proof.hpp>
#include <advanced/Retoucher.hpp>
#include <advanced/Sighting.hpp>
#include <algorithm>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <polyglue/data-ref.hpp>
#include <polyglue/weak-ref.hpp>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace app::advanced::fixture {

// Reads and writes the bytes JavaScript lends in place, keeps a shared reference to a photo and hands out new zero-filled photos.
class CppDarkroom final : public Darkroom {
   public:
    uint32_t checksum(std::span<const std::uint8_t> photo) override {
        uint32_t sum = 0;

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

    polyglue::DataRef blank(int32_t size) override {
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

    // An album that holds the photo under its own name.
    std::map<std::string, polyglue::DataRef> albumOf(polyglue::DataRef photo) override {
        return {{"photo", std::move(photo)}};
    }

    // The photo when there is one, or a failure that says it is missing.
    polyglue::Result<polyglue::DataRef, std::string> pick(std::optional<polyglue::DataRef> photo) override {
        if (!photo) {
            return polyglue::Result<polyglue::DataRef, std::string>::failure("missing");
        }

        return polyglue::Result<polyglue::DataRef, std::string>::success(std::move(*photo));
    }

    void remember(polyglue::WeakRef<Darkroom> darkroom) override {
        storedRemembered = std::move(darkroom);
    }

    polyglue::WeakRef<Darkroom> recall() override {
        return storedRemembered;
    }

    // The JavaScript retoucher receives the weak darkroom and answers with one, which C++ locks.
    std::string recognize(std::shared_ptr<Retoucher> retoucher, polyglue::WeakRef<Darkroom> darkroom) override {
        return retoucher->notice(std::move(darkroom)).lock() ? "live" : "gone";
    }

    Sighting resight(Sighting sighting) override {
        sighting.name += "!";
        return sighting;
    }

    // The retoucher picks one darkroom of the sighting and redirects the sighting to it, so weak references cross into JavaScript and back.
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

    // The JavaScript retoucher reverses the line, keeps the rooms that start with a vowel and names the first darkroom, and C++ answers with the ones it still reaches.
    std::vector<polyglue::WeakRef<Darkroom>> roster(std::shared_ptr<Retoucher> retoucher, std::vector<polyglue::WeakRef<Darkroom>> darkrooms, std::map<std::string, polyglue::WeakRef<Darkroom>> named) override {
        auto lined = retoucher->line(darkrooms);
        const auto kept = retoucher->rooms(std::move(named));
        const auto first = retoucher->first(std::move(darkrooms));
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

}  // namespace app::advanced::fixture

#endif
