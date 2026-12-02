#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <utility>


#include "downloads.hpp"

namespace app::downloads::example {

// Observes the caller's token itself, because passing a token grants no cancel authority and implies no observation.
class CppDownloads final : public app::downloads::Downloads::Provider {
   public:
    int32_t probe(int32_t size, polyglue::CancellationToken cancellation) override {
        return cancellation.requested() ? -1 : size;
    }

    // A pre-cancelled token rejects the work, a positive size completes at once and zero keeps the operation pending.
    void download(int32_t size, polyglue::CancellationToken cancellation, polyglue::Completion<int32_t> completion) override {
        if (cancellation.requested()) {
            (void)completion.fail(polyglue::Status::Cancelled);
            return;
        }

        if (size > 0) {
            (void)completion.complete(size);
            return;
        }

        const std::scoped_lock lock(mutex);
        token.emplace(std::move(cancellation));
        storedPending.emplace(std::move(completion));
    }

    bool pending() override {
        const std::scoped_lock lock(mutex);
        return storedPending.has_value();
    }

    bool sawCancellation() override {
        const std::scoped_lock lock(mutex);
        return token && token->requested();
    }

    int32_t check(std::shared_ptr<app::downloads::Fetcher> fetcher, polyglue::CancellationToken cancellation) override {
        return fetcher->fetch(7, std::move(cancellation));
    }

   private:
    std::mutex mutex;
    std::optional<polyglue::CancellationToken> token;
    std::optional<polyglue::Completion<int32_t>> storedPending;
};

}  // namespace app::downloads::example

namespace app::downloads {

std::shared_ptr<Downloads> Downloads::shared() {
    static const auto instance = Downloads::wrap(std::make_shared<example::CppDownloads>());
    return instance;
}

}  // namespace app::downloads
