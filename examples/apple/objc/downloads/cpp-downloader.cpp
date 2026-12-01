#include "cpp-downloader.hpp"

#include <polyglue/service-registry.hpp>

#include <utility>

namespace fixture {

int32_t CppDownloader::probe(int32_t size, polyglue::CancellationToken cancellation) {
    return cancellation.requested() ? -1 : size;
}

void CppDownloader::download(int32_t size, polyglue::CancellationToken cancellation, polyglue::Completion<int32_t> completion) {
    if (size > 0) {
        (void)completion.complete(size);
        return;
    }

    const std::lock_guard<std::mutex> lock(storedLock);
    storedTokens.push_back(std::move(cancellation));
    storedPending.push_back(std::move(completion));
}

void CppDownloader::hold(polyglue::Completion<int32_t> completion) {
    const std::lock_guard<std::mutex> lock(storedLock);
    storedPending.push_back(std::move(completion));
}

// C++ owns the source, so the Objective-C watcher only observes it.
bool CppDownloader::watch(std::shared_ptr<objc_downloads::Watcher> watcher, bool cancelled) {
    polyglue::CancellationSource source;

    if (cancelled) {
        source.cancel();
    }

    return watcher->observe(source.token());
}

}  // namespace fixture

void objc_downloads::Setup::install() {
    polyglue::ServiceRegistry::set<objc_downloads::Downloader>(std::make_shared<fixture::CppDownloader>());
}
