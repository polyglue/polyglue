#ifndef POLYGLUE_EXAMPLE_CPP_METER_HPP
#define POLYGLUE_EXAMPLE_CPP_METER_HPP

#include <cstdint>
#include <memory>
#include <string>
#include <utility>

#include "polyglue-native.hpp"

namespace app::meter {

// Calls Kotlin closures during a call, keeps one until it forgets it, calls a one-shot closure once and passes C++ closures to a Kotlin watcher.
class CppMeter final : public Meter {
   public:
    int64_t run(int64_t size, Progress progress) override {
        int64_t done = 0;

        while (done < size && progress(done + 1, size)) {
            ++done;
        }

        return done;
    }

    void keep(Progress progress) override {
        kept = std::move(progress);
    }

    bool fire(int64_t done) override {
        return kept(done, done);
    }

    void forget() override {
        kept = nullptr;
    }

    std::string once(Label label, std::string text) override {
        auto first = label(text);

        try {
            (void)label(text);
            return "invoked twice";
        } catch (const polyglue::RuntimeError& error) {
            return error.status() == polyglue::Status::InvalidState ? first : "unexpected status";
        }
    }

    // Each step that holds sends a bit, so a missing or repeated callback changes the result.
    int64_t drive(std::shared_ptr<Watcher> watcher) override {
        int64_t steps = 0;
        const auto observed = watcher->observe(4, [&steps](int64_t done, int64_t total) {
            ++steps;
            return done < total;
        });
        auto held = std::make_shared<int64_t>(0);
        std::weak_ptr<int64_t> released = held;
        watcher->hold([held](int64_t done, int64_t) {
            *held += done;
            return true;
        });
        held.reset();
        const bool poked = watcher->poke(5) && watcher->poke(6);
        const bool alive = !released.expired() && *released.lock() == 11;
        watcher->drop();
        const bool dropped = released.expired();
        const auto stale = watcher->stale();
        int64_t result = observed * 1000 + steps * 100;
        result += poked ? 1 : 0;
        result += alive ? 2 : 0;
        result += dropped ? 4 : 0;
        result += stale == POLYGLUE_STALE_HANDLE ? 8 : 0;
        return result;
    }

   private:
    Progress kept;
};

}  // namespace app::meter

#endif
