#pragma once

#include <algorithm>
#include <cstdint>
#include <darkroom/Crowd.hpp>
#include <darkroom/Darkroom.hpp>
#include <darkroom/Lab.hpp>
#include <darkroom/Proof.hpp>
#include <darkroom/Retoucher.hpp>
#include <darkroom/Sighting.hpp>
#include <darkroom/Weigh.hpp>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <polyglue/data-ref.hpp>
#include <polyglue/runtime-error.hpp>
#include <polyglue/service-registry.hpp>
#include <polyglue/weak-ref.hpp>
#include <span>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace darkroom {

// Reads and writes the bytes Dart lends in place, keeps a shared reference to a photo and hands out new zero-filled photos. It is a provider because it completes an async operation.
class CppDarkroom final : public Darkroom {
   public:
    using Members = decltype(std::declval<Darkroom&>().members(std::declval<Crowd>()));
    using Crowds = decltype(std::declval<Darkroom&>().crowds(std::declval<Crowd>()));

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

    void album(Proof proof, polyglue::Completion<std::vector<Proof>> completion) override {
        Proof copy{proof.photo.slice(1, proof.photo.size() - 1), proof.caption + " copy"};
        (void)completion.complete(std::vector<Proof>{std::move(proof), std::move(copy)});
    }

    void noticeLater(polyglue::WeakRef<Darkroom> room, polyglue::Completion<polyglue::WeakRef<Darkroom>> completion) override {
        (void)completion.complete(std::move(room));
    }

    void regroupLater(polyglue::WeakRef<Darkroom> lead, Crowd crowd, polyglue::Completion<Crowd> completion) override {
        std::reverse(crowd.members.begin(), crowd.members.end());
        crowd.lead = polyglue::Result<polyglue::WeakRef<Darkroom>, std::string>::success(std::move(lead));
        (void)completion.complete(std::move(crowd));
    }

    // Starts the async operation of the Dart retoucher here, and a worker thread waits for its answer, so the isolate stays free to run it.
    void relayLater(std::shared_ptr<Retoucher> retoucher, polyglue::WeakRef<Darkroom> lead, Crowd crowd, polyglue::Completion<Crowd> completion) override {
        auto regrouped = retoucher->regroupLater(std::move(lead), std::move(crowd));

        // clang-format off
        startWorker([regrouped = std::move(regrouped), completion = std::move(completion)]() mutable {
            try {
                (void)completion.complete(regrouped.get());
            } catch (const polyglue::RuntimeError& error) {
                (void)completion.fail(error.status(), error.what());
            }
        });
        // clang-format on
    }

    // A worker thread sends each member and waits while the reader has no room, so the stream works whichever side reads it.
    Members members(Crowd crowd) override {
        auto [producer, source] = Members::create(2);

        // clang-format off
        startWorker([members = std::move(crowd.members), producer = std::move(producer)]() mutable {
            for (const auto& member : members) {
                if (producer.send(member) != polyglue::Status::Ok) {
                    return;
                }
            }

            (void)producer.end();
        });
        // clang-format on

        return std::move(source);
    }

    Crowds crowds(Crowd crowd) override {
        auto [producer, source] = Crowds::create(2);

        // clang-format off
        startWorker([crowd = std::move(crowd), producer = std::move(producer)]() mutable {
            for (std::int32_t index = 0; index < 2; ++index) {
                if (producer.send(crowd) != polyglue::Status::Ok) {
                    return;
                }
            }

            (void)producer.end();
        });
        // clang-format on

        return std::move(source);
    }

    Members relayMembers(std::shared_ptr<Retoucher> retoucher, Crowd crowd) override {
        return retoucher->members(std::move(crowd));
    }

    Crowds relayCrowds(std::shared_ptr<Retoucher> retoucher, Crowd crowd) override {
        return retoucher->crowds(std::move(crowd));
    }

    // Hands the Dart lab proofs that hold shared photos to mount. The isolate runs it after this call returns, so the darkroom keeps the pending result until mounted() reads it.
    void orderMount() override {
        const std::vector<std::uint8_t> dawn{7};
        const std::vector<std::uint8_t> dusk{8, 9};
        storedMount.emplace(polyglue::ServiceRegistry::get<Lab>()->mount({Proof{polyglue::DataRef::copy(dawn), "dawn"}, Proof{polyglue::DataRef::copy(dusk), "dusk"}}));
    }

    // The caption and bytes of the mounted proof, or an empty text while the Dart lab is still working.
    std::string mounted() override {
        if (!storedMount || !storedMount->await_ready()) {
            return "";
        }

        auto mount = std::move(*storedMount);
        storedMount.reset();
        const auto proof = mount.get();

        if (!proof) {
            return "none";
        }

        std::string result = proof->caption + ":";
        // clang-format off
        proof->photo.read([&](std::span<const std::uint8_t> bytes) {
            for (const auto byte : bytes) {
                result += std::to_string(byte);
            }
        });
        // clang-format on
        return result;
    }

    // Completes with a slice of the photo Dart passed, which shares its bytes.
    void develop(polyglue::DataRef photo, polyglue::Completion<polyglue::DataRef> completion) override {
        (void)completion.complete(photo.slice(1, photo.size() - 1));
    }

    // Hands the Dart lab in its service slot a shared photo to develop. The isolate runs it after this call returns, so the darkroom keeps the pending result until developed() reads it.
    void order() override {
        const std::vector<std::uint8_t> photo{5, 6};
        storedDevelopment.emplace(polyglue::ServiceRegistry::get<Lab>()->develop(polyglue::DataRef::copy(photo)));
    }

    // The developed photo as text, or an empty text while the Dart retoucher is still working.
    std::string developed() override {
        if (!storedDevelopment || !storedDevelopment->await_ready()) {
            return "";
        }

        auto development = std::move(*storedDevelopment);
        storedDevelopment.reset();
        std::string result;
        // clang-format off
        development.get().read([&](std::span<const std::uint8_t> bytes) {
            for (const auto byte : bytes) {
                result += std::to_string(byte);
            }
        });
        // clang-format on
        return result;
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

    // The Dart retoucher receives the weak darkroom and answers with one, which C++ locks.
    std::string recognize(std::shared_ptr<Retoucher> retoucher, polyglue::WeakRef<Darkroom> darkroom) override {
        return retoucher->notice(std::move(darkroom)).lock() ? "live" : "gone";
    }

    Sighting resight(Sighting sighting) override {
        sighting.name += "!";
        return sighting;
    }

    // The retoucher picks one darkroom of the sighting and redirects the sighting to it, so weak references cross into Dart and back.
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

    // The Dart retoucher reverses the line, keeps the rooms that start with a vowel and names the first darkroom, and C++ answers with the ones it still reaches.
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

    // Weighs each frame on a worker thread, which waits while the Dart isolate answers, and fails with the status of a failed weigh.
    void weighRoll(int32_t frames, Weigh weigh, polyglue::Completion<int32_t> completion) override {
        // clang-format off
        startWorker([frames, weigh = std::move(weigh), completion = std::move(completion)] {
            int32_t total = 0;

            try {
                for (int32_t frame = 1; frame <= frames; ++frame) {
                    total += weigh(frame);
                }
            } catch (const polyglue::RuntimeError& error) {
                (void)completion.fail(error.status());
                return;
            }

            (void)completion.complete(total);
        });
        // clang-format on
    }

    // Lends a photo to a Dart retoucher from a worker thread and completes with its measure.
    void measureAside(std::shared_ptr<Retoucher> retoucher, int32_t size, polyglue::Completion<uint32_t> completion) override {
        // clang-format off
        startWorker([retoucher = std::move(retoucher), size, completion = std::move(completion)] {
            const std::vector<std::uint8_t> photo(static_cast<std::size_t>(size), 7);

            try {
                (void)completion.complete(retoucher->measure(photo));
            } catch (const polyglue::RuntimeError& error) {
                (void)completion.fail(error.status());
            }
        });
        // clang-format on
    }

    void scaleBy(int32_t factor, polyglue::Completion<Weigh> completion) override {
        // clang-format off
        (void)completion.complete(Weigh([factor](int32_t frame) { return frame * factor; }));
        // clang-format on
    }

    void weighMaybe(int32_t frames, std::optional<Weigh> weigh, polyglue::Completion<int32_t> completion) override {
        if (!weigh) {
            (void)completion.complete(-1);
            return;
        }

        int32_t total = 0;

        for (int32_t frame = 1; frame <= frames; ++frame) {
            total += (*weigh)(frame);
        }

        (void)completion.complete(total);
    }

    // Hands the Dart lab a C++ callback that answers three per frame. The isolate runs the lab after this call returns, so the darkroom keeps the pending weight until weighed() reads it.
    void orderWeigh(int32_t frames) override {
        // clang-format off
        storedWeight.emplace(polyglue::ServiceRegistry::get<Lab>()->weigh(frames, [](int32_t frame) { return frame * 3; }));
        // clang-format on
    }

    int32_t weighed() override {
        if (!storedWeight || !storedWeight->await_ready()) {
            return -1;
        }

        auto weight = std::move(*storedWeight);
        storedWeight.reset();
        return weight.get();
    }

    void hire(std::shared_ptr<Retoucher> retoucher) override {
        storedRetoucher = std::move(retoucher);
    }

    std::shared_ptr<Retoucher> hired() override {
        return storedRetoucher;
    }

    std::vector<std::shared_ptr<Retoucher>> hiredCrew() override {
        return {storedRetoucher, storedRetoucher};
    }

    polyglue::WeakRef<Retoucher> hiredWeakly() override {
        return polyglue::WeakRef<Retoucher>(storedRetoucher);
    }

    void hiredLater(polyglue::Completion<std::shared_ptr<Retoucher>> completion) override {
        (void)completion.complete(storedRetoucher);
    }

   private:
    template <typename Work>
    void startWorker(Work work) {
        const std::lock_guard lock(storedWorkersMutex);
        storedWorkers.emplace_back(std::move(work));
    }

    polyglue::DataRef storedKept;
    std::optional<polyglue::Future<polyglue::DataRef>> storedDevelopment;
    std::optional<polyglue::Future<std::optional<Proof>>> storedMount;
    std::optional<polyglue::Future<int32_t>> storedWeight;
    polyglue::WeakRef<Darkroom> storedRemembered;
    std::shared_ptr<Retoucher> storedRetoucher;
    std::mutex storedWorkersMutex;
    std::vector<std::jthread> storedWorkers;
};

}  // namespace darkroom
