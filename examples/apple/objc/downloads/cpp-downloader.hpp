#ifndef OBJC_DOWNLOADS_CPP_DOWNLOADER_HPP
#define OBJC_DOWNLOADS_CPP_DOWNLOADER_HPP

#include <downloads/Downloader.hpp>

#include <atomic>
#include <mutex>
#include <vector>

namespace fixture {

// A C++ downloader that completes a download at once and keeps a held one pending.
class CppDownloader final : public downloads::Downloader {
   public:
    CppDownloader() noexcept;

    // The downloaders C++ has opened, so a check can prove that shared() opens one downloader and create() opens a new one each time.
    static int32_t opened() noexcept;

    void download(int32_t size, polyglue::Completion<int32_t> completion) override;
    void hold(polyglue::Completion<int32_t> completion) override;

   private:
    std::mutex storedLock;
    std::vector<polyglue::Completion<int32_t>> storedPending;
    static inline std::atomic<int32_t> storedOpened{0};
};

}  // namespace fixture

#endif
