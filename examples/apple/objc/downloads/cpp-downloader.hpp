#ifndef OBJC_DOWNLOADS_CPP_DOWNLOADER_HPP
#define OBJC_DOWNLOADS_CPP_DOWNLOADER_HPP

#include <objc-downloads.hpp>

#include <atomic>
#include <memory>
#include <mutex>
#include <vector>

namespace fixture {

// A C++ downloader that completes sized downloads at once and keeps empty downloads and held calls pending.
class CppDownloader final : public objc_downloads::Downloader::Provider {
   public:
    CppDownloader() noexcept;

    // The downloaders C++ has opened, so a check can prove that shared() opens one downloader and create() opens a new one each time.
    static int32_t opened() noexcept;

    int32_t probe(int32_t size, polyglue::CancellationToken cancellation) override;
    void download(int32_t size, polyglue::CancellationToken cancellation, polyglue::Completion<int32_t> completion) override;
    void hold(polyglue::Completion<int32_t> completion) override;
    bool watch(std::shared_ptr<objc_downloads::Watcher> watcher, bool cancelled) override;

   private:
    std::mutex storedLock;
    std::vector<polyglue::CancellationToken> storedTokens;
    std::vector<polyglue::Completion<int32_t>> storedPending;
    static inline std::atomic<int32_t> storedOpened{0};
};

}  // namespace fixture

#endif
