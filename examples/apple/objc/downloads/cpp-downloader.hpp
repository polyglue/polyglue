#ifndef OBJC_DOWNLOADS_CPP_DOWNLOADER_HPP
#define OBJC_DOWNLOADS_CPP_DOWNLOADER_HPP

#include <polyglue-native.hpp>

#include <memory>
#include <mutex>
#include <vector>

namespace fixture {

// A C++ downloader that completes sized downloads at once and keeps empty downloads and held calls pending.
class CppDownloader final : public objc_downloads::Downloader::Provider {
   public:
    int32_t probe(int32_t size, polyglue::CancellationToken cancellation) override;
    void download(int32_t size, polyglue::CancellationToken cancellation, polyglue::Completion<int32_t> completion) override;
    void hold(polyglue::Completion<int32_t> completion) override;
    bool watch(std::shared_ptr<objc_downloads::Watcher> watcher, bool cancelled) override;

   private:
    std::mutex storedLock;
    std::vector<polyglue::CancellationToken> storedTokens;
    std::vector<polyglue::Completion<int32_t>> storedPending;
};

}  // namespace fixture

#endif
