#ifndef POLYGLUE_DART_RELEASER_HPP
#define POLYGLUE_DART_RELEASER_HPP

#include <condition_variable>
#include <mutex>
#include <new>
#include <system_error>
#include <thread>
#include <utility>
#include <vector>

namespace polyglue::dart {

// Releases the references the Dart collector drops. Releasing one can run native destructors that reach Dart implementations, and the VM forbids every callback, a listener included, while a finalizer runs, so one process-wide thread releases them after the finalizer returns, as Java's Cleaner does.
class Releaser {
   public:
    using Release = void (*)(void* storage) noexcept;

    // Hands one dropped reference to the releaser thread. A finalizer has no caller to report to: when the queue cannot grow or the thread cannot start, the reference stays alive.
    static void defer(Release release, void* storage) noexcept {
        auto* releaser = shared();

        if (releaser == nullptr) {
            return;
        }

        {
            const std::lock_guard lock(releaser->storedMutex);

            if (!releaser->start()) {
                return;
            }

            try {
                releaser->storedPending.emplace_back(release, storage);
            } catch (const std::bad_alloc&) {
                return;
            }
        }

        releaser->storedReady.notify_one();
    }

   private:
    // The releaser lives as long as the process, so its detached thread never waits on a destroyed queue during exit.
    static Releaser* shared() noexcept {
        static auto* releaser = new (std::nothrow) Releaser();
        return releaser;
    }

    bool start() noexcept {
        if (storedStarted) {
            return true;
        }

        try {
            std::thread(&Releaser::run, this).detach();
        } catch (const std::system_error&) {
            return false;
        }

        storedStarted = true;
        return true;
    }

    // Each release runs outside the lock, because it can run native destructors.
    void run() noexcept {
        std::unique_lock lock(storedMutex);

        while (true) {
            storedReady.wait(lock, [this] { return !storedPending.empty(); });
            auto batch = std::exchange(storedPending, {});
            lock.unlock();

            for (const auto& [release, storage] : batch) {
                release(storage);
            }

            lock.lock();
        }
    }

    std::mutex storedMutex;
    std::condition_variable storedReady;
    std::vector<std::pair<Release, void*>> storedPending;
    bool storedStarted = false;
};

}  // namespace polyglue::dart

#endif
