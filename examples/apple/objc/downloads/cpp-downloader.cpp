#include "cpp-downloader.hpp"

#include <utility>

namespace fixture {

CppDownloader::CppDownloader() noexcept {
    ++storedOpened;
}

int32_t CppDownloader::opened() noexcept {
    return storedOpened.load();
}

void CppDownloader::download(int32_t size, polyglue::Completion<int32_t> completion) {
    (void)completion.complete(size);
}

void CppDownloader::hold(polyglue::Completion<int32_t> completion) {
    const std::lock_guard<std::mutex> lock(storedLock);
    storedPending.push_back(std::move(completion));
}

}  // namespace fixture

std::shared_ptr<downloads::Downloader> downloads::Downloader::create() {
    return std::make_shared<fixture::CppDownloader>();
}

std::shared_ptr<downloads::Downloader> downloads::Downloader::shared() {
    static const auto instance = std::make_shared<fixture::CppDownloader>();
    return instance;
}

int32_t downloads::Downloader::opened() {
    return fixture::CppDownloader::opened();
}
