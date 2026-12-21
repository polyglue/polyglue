#ifndef ATELIER_CPP_GALLERY_HPP
#define ATELIER_CPP_GALLERY_HPP

#include <algorithm>
#include <cstdint>
#include <atelier.hpp>
#include <memory>
#include <mutex>
#include <optional>
#include <polyglue/cancellation-token.hpp>
#include <polyglue/data-ref.hpp>
#include <polyglue/status.hpp>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "cpp-ruler.hpp"

namespace atelier {

// Answers prices at once and holds one request until resume() completes it or its caller cancels it, so Python awaits work that finishes on a later call.
class CppGallery final : public Gallery::Provider {
   public:
    using Members = decltype(std::declval<Gallery&>().members(std::declval<Crowd>()));
    using Crowds = decltype(std::declval<Gallery&>().crowds(std::declval<Crowd>()));

    CppGallery() = default;
    CppGallery(const CppGallery&) = delete;
    CppGallery& operator=(const CppGallery&) = delete;

    ~CppGallery() override {
        for (auto& worker : workers) {
            worker.join();
        }
    }

    void sketch(std::int32_t strokes, Progress progress, polyglue::Completion<std::int32_t> completion) override {
        workers.emplace_back([strokes, progress = std::move(progress), completion = std::move(completion)]() mutable {
            std::int32_t done = 0;

            while (done < strokes && progress(done + 1, strokes)) {
                ++done;
            }

            (void)completion.complete(done);
        });
    }

    void pacing(std::int32_t step, polyglue::Completion<Progress> completion) override {
        (void)completion.complete(Progress([step](std::int32_t done, std::int32_t total) { return done + step <= total; }));
    }

    // The caption works once until the operation completes, so a second call from the worker reports InvalidState.
    void frame(Caption caption, std::string title, polyglue::Completion<std::string> completion) override {
        workers.emplace_back([caption = std::move(caption), title = std::move(title), completion = std::move(completion)]() mutable {
            auto first = caption(title);

            try {
                (void)caption(title);
                (void)completion.complete(std::string("invoked twice"));
            } catch (const polyglue::RuntimeError& error) {
                (void)completion.complete(error.status() == polyglue::Status::InvalidState ? std::move(first) : std::string("unexpected status"));
            }
        });
    }

    void probe(std::int32_t strokes, std::optional<Progress> progress, polyglue::Completion<std::int32_t> completion) override {
        if (!progress) {
            (void)completion.complete(std::int32_t{-1});
            return;
        }

        workers.emplace_back([strokes, progress = std::move(*progress), completion = std::move(completion)]() mutable {
            std::int32_t done = 0;

            while (done < strokes && progress(done + 1, strokes)) {
                ++done;
            }

            (void)completion.complete(done);
        });
    }

    void spin(std::int32_t count, Spinner spinner, polyglue::Completion<std::int64_t> completion) override {
        workers.emplace_back([count, spinner = std::move(spinner), completion = std::move(completion)]() mutable {
            auto pieces = spinner(count).subscribe();
            std::int64_t spun = 0;

            while (const auto piece = pieces.next()) {
                spun += *piece;
            }

            (void)completion.complete(spun);
        });
    }

    void stack(Mount mount, polyglue::Completion<std::string> completion) override {
        auto framed = mount.caption("a");
        storedMount = std::move(mount);
        (void)completion.complete(std::move(framed));
    }

    std::string restack(std::string title) override { return storedMount ? storedMount->caption(title) : ""; }

    void price(std::string title, polyglue::Completion<std::int64_t> completion) override {
        (void)completion.complete(static_cast<std::int64_t>(title.size()) * 100);
    }

    void hold(polyglue::CancellationToken token, polyglue::Completion<std::string> completion) override {
        const std::scoped_lock lock(storedMutex);
        storedToken.emplace(std::move(token));
        storedHeld.emplace(std::move(completion));
    }

    void noticeLater(polyglue::WeakRef<Darkroom> room, polyglue::Completion<polyglue::WeakRef<Darkroom>> completion) override {
        (void)completion.complete(std::move(room));
    }

    void regroupLater(polyglue::WeakRef<Darkroom> lead, Crowd crowd, polyglue::Completion<Crowd> completion) override {
        std::reverse(crowd.members.begin(), crowd.members.end());
        crowd.lead = polyglue::Result<polyglue::WeakRef<Darkroom>, std::string>::success(std::move(lead));
        (void)completion.complete(std::move(crowd));
    }

    // Starts the coroutine of the Python courier here, and a worker thread waits for its answer, so the event loop stays free to run it.
    void relayLater(std::shared_ptr<Courier> courier, polyglue::WeakRef<Darkroom> lead, Crowd crowd, polyglue::Completion<Crowd> completion) override {
        auto regrouped = courier->regroupLater(std::move(lead), std::move(crowd));
        const std::scoped_lock lock(storedMutex);

        workers.emplace_back([regrouped = std::move(regrouped), completion = std::move(completion)]() mutable {
            (void)completion.complete(regrouped.get());
        });
    }

    // A worker thread sends each member and waits while the reader has no room, so the stream works whichever side reads it.
    Members members(Crowd crowd) override {
        auto [producer, source] = Members::create(2);
        const std::scoped_lock lock(storedMutex);

        workers.emplace_back([members = std::move(crowd.members), producer = std::move(producer)]() mutable {
            for (const auto& member : members) {
                if (producer.send(member) != polyglue::Status::Ok) {
                    return;
                }
            }

            (void)producer.end();
        });

        return std::move(source);
    }

    Crowds crowds(Crowd crowd) override {
        auto [producer, source] = Crowds::create(2);
        const std::scoped_lock lock(storedMutex);

        workers.emplace_back([crowd = std::move(crowd), producer = std::move(producer)]() mutable {
            for (std::int32_t index = 0; index < 2; ++index) {
                if (producer.send(crowd) != polyglue::Status::Ok) {
                    return;
                }
            }

            (void)producer.end();
        });

        return std::move(source);
    }

    Members relayMembers(std::shared_ptr<Courier> courier, Crowd crowd) override {
        return courier->members(std::move(crowd));
    }

    Crowds relayCrowds(std::shared_ptr<Courier> courier, Crowd crowd) override {
        return courier->crowds(std::move(crowd));
    }

    void album(Proof proof, polyglue::Completion<std::vector<Proof>> completion) override {
        Proof copy{proof.photo.slice(1, proof.photo.size() - 1), proof.caption + " copy"};
        (void)completion.complete(std::vector<Proof>{std::move(proof), std::move(copy)});
    }

    // Completes with a slice of the photo Python passed, which shares its bytes.
    void develop(polyglue::DataRef photo, polyglue::Completion<polyglue::DataRef> completion) override {
        (void)completion.complete(photo.slice(1, photo.size() - 1));
    }

    bool resume(std::string answer) override {
        auto held = take(false);

        if (!held) {
            return false;
        }

        (void)held->complete(std::move(answer));
        return true;
    }

    // Ends the held request with CANCELLED once its token reports the caller's cancellation.
    bool cancelled() override {
        auto held = take(true);

        if (!held) {
            return false;
        }

        (void)held->fail(polyglue::Status::Cancelled, "The caller cancelled the held request");
        return true;
    }

    void lend(std::string title, polyglue::Completion<std::shared_ptr<Tool>> completion) override {
        (void)title;
        const std::shared_ptr<Tool> ruler = std::make_shared<CppRuler>();
        (void)completion.complete(ruler);
    }

    void rack(std::vector<Shelf> shelves, polyglue::Completion<std::optional<Shelf>> completion) override {
        (void)completion.complete(shelves.empty() ? std::optional<Shelf>() : std::optional<Shelf>(shelves.back()));
    }

    void refuse(std::int32_t code, polyglue::Completion<std::int32_t> completion) override {
        (void)completion.fail(polyglue::Status::InvalidArgument, "No painting has code " + std::to_string(code));
    }

   private:
    // Takes the held request out under the lock, so its completion runs Python code after the lock is released.
    std::optional<polyglue::Completion<std::string>> take(bool onlyCancelled) {
        const std::scoped_lock lock(storedMutex);

        if (!storedHeld || (onlyCancelled && !storedToken->requested())) {
            return std::nullopt;
        }

        storedToken.reset();
        return std::exchange(storedHeld, std::nullopt);
    }

    std::mutex storedMutex;
    std::optional<polyglue::CancellationToken> storedToken;
    std::optional<polyglue::Completion<std::string>> storedHeld;
    std::optional<Mount> storedMount;
    std::vector<std::thread> workers;
};

}  // namespace atelier

#endif
