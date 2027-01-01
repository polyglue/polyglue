#include <condition_variable>
#include <cstdint>
#include <memory>
#include <mutex>
#include <queue>
#include <thread>
#include <unordered_map>
#include <utility>

#include <downloads/Downloads.hpp>

namespace app::downloads::example {

// Completes downloads on a thread of its own, so the end of a download races with the cancel of its caller.
class CppDownloads final : public app::downloads::Downloads {
   public:
    CppDownloads() : worker([this] { run(); }) {}

    ~CppDownloads() override {
        {
            const std::scoped_lock lock(mutex);
            stopping = true;
        }

        changed.notify_one();
        worker.join();
    }

    void download(int32_t size, polyglue::Completion<int32_t> completion) override {
        if (size == 0) {
            wait(std::make_shared<polyglue::Completion<int32_t>>(std::move(completion)));
            return;
        }

        {
            const std::scoped_lock lock(mutex);
            finished.emplace(size, std::move(completion));
        }

        changed.notify_one();
    }

    int32_t waiting() override {
        const std::scoped_lock lock(mutex);
        return static_cast<int32_t>(held.size());
    }

   private:
    // The stop can run before onCancel returns, so it takes the lock itself, and the last owner of the completion ends the download.
    void wait(const std::shared_ptr<polyglue::Completion<int32_t>>& completion) {
        std::uint64_t ticket = 0;

        {
            const std::scoped_lock lock(mutex);
            ticket = ++issued;
            held.emplace(ticket, completion);
        }

        (void)completion->onCancel([this, ticket] { release(ticket); });
    }

    void release(std::uint64_t ticket) {
        std::shared_ptr<polyglue::Completion<int32_t>> ended;
        const std::scoped_lock lock(mutex);
        const auto found = held.find(ticket);

        if (found != held.end()) {
            ended = std::move(found->second);
            held.erase(found);
        }
    }

    void run() {
        std::unique_lock lock(mutex);

        while (true) {
            changed.wait(lock, [this] { return stopping || !finished.empty(); });

            if (finished.empty()) {
                return;
            }

            finish(lock);
        }
    }

    // The completion ends while the lock is free, because its end can call into the caller.
    void finish(std::unique_lock<std::mutex>& lock) {
        {
            const auto [size, completion] = std::move(finished.front());
            finished.pop();
            lock.unlock();
            (void)completion.complete(size);
        }

        lock.lock();
    }

    std::mutex mutex;
    std::condition_variable changed;
    std::queue<std::pair<int32_t, polyglue::Completion<int32_t>>> finished;
    std::unordered_map<std::uint64_t, std::shared_ptr<polyglue::Completion<int32_t>>> held;
    std::uint64_t issued = 0;
    bool stopping = false;
    std::thread worker;
};

}  // namespace app::downloads::example

namespace app::downloads {

std::shared_ptr<Downloads> Downloads::shared() {
    static const auto instance = std::make_shared<example::CppDownloads>();
    return instance;
}

}  // namespace app::downloads
