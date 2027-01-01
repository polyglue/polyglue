#include <atomic>
#include <condition_variable>
#include <coroutine>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <functional>
#include <latch>
#include <memory>
#include <mutex>
#include <optional>
#include <polyglue/async-abi.hpp>
#include <polyglue/async-callback.hpp>
#include <polyglue/runtime-error.hpp>
#include <polyglue/task.hpp>
#include <semaphore>
#include <string>
#include <thread>
#include <utility>

namespace polyglue::test {

// Answers and cancellations that reach a task from other threads while it suspends, continues or ends.
class TaskRacesTest {
   public:
    static void run() {
        continuesWithWhatAnotherThreadWrote();
        cancelsWhileTheTaskSuspends();

        for (const bool queued : {false, true}) {
            answersWhileTheTaskSuspends(queued);
            cancelsWhileTheAnswerArrives(queued);
        }
    }

   private:
    using Ask = AsyncCallback<std::string(std::string)>;

    // One thread that runs functions in order.
    class Worker {
       public:
        Worker() : storedThread([this] { work(); }) {}

        ~Worker() {
            post(nullptr);
            storedThread.join();
        }

        void post(std::function<void()> work) {
            const std::lock_guard lock(storedMutex);
            storedWork.push_back(std::move(work));
            storedChanged.notify_one();
        }

        TaskExecutor executor() {
            // clang-format off
            return [this](std::function<void()> work) { post(std::move(work)); };
            // clang-format on
        }

        [[nodiscard]] std::thread::id id() const { return storedThread.get_id(); }

       private:
        // An empty function ends the thread.
        void work() {
            while (const auto next = take()) {
                next();
            }
        }

        std::function<void()> take() {
            std::unique_lock lock(storedMutex);
            // clang-format off
            storedChanged.wait(lock, [this] { return !storedWork.empty(); });
            // clang-format on
            auto next = std::move(storedWork.front());
            storedWork.pop_front();
            return next;
        }

        std::mutex storedMutex;
        std::condition_variable storedChanged;
        std::deque<std::function<void()>> storedWork;
        std::thread storedThread;
    };

    // Tells the test when the frame that holds it is gone.
    class Guard {
       public:
        explicit Guard(std::binary_semaphore& gone) : storedGone(&gone) {}
        Guard(Guard&& other) noexcept : storedGone(std::exchange(other.storedGone, nullptr)) {}

        ~Guard() {
            if (storedGone != nullptr) {
                storedGone->release();
            }
        }

       private:
        std::binary_semaphore* storedGone;
    };

    static void check(bool condition, int line) {
        if (!condition) {
            std::fprintf(stderr, "Task races failed at line %d\n", line);
            std::abort();
        }
    }

    template <typename T>
    static Future<T> begin(Task<T> task, TaskExecutor executor) {
        // clang-format off
        return detail::AsyncAbi::run<T>("shop.Loader.load", [task = std::move(task), executor = std::move(executor)](Completion<T> completion) mutable { std::move(task).start(std::move(completion), std::move(executor)); });
        // clang-format on
    }

    static Task<std::size_t> relay(Ask ask) {
        const auto answer = co_await ask("a");
        co_return answer.size();
    }

    static Task<std::size_t> relayMany(Ask ask, int rounds, std::thread::id place) {
        std::size_t total = 0;

        for (int round = 0; round < rounds; ++round) {
            total += co_await relay(ask);
            check(place == std::thread::id() || place == std::this_thread::get_id(), __LINE__);
        }

        co_return total;
    }

    static Task<std::size_t> relayTwice(Guard, Ask ask) {
        const auto first = co_await relay(ask);
        co_return first + co_await relay(ask);
    }

    // An awaitable of the app, which a task awaits unchanged. Another thread ends the coroutine before the suspension returns, and nothing but the task orders the two threads.
    class Elsewhere {
       public:
        bool await_ready() const { return false; }

        void await_suspend(std::coroutine_handle<> waiter) {
            ended.store(false, std::memory_order_relaxed);
            // clang-format off
            std::thread([waiter] { waiter.resume(); ended.store(true, std::memory_order_relaxed); }).detach();
            // clang-format on

            while (!ended.load(std::memory_order_relaxed)) {
                std::this_thread::yield();
            }
        }

        void await_resume() const {}

       private:
        // Not on the stack, whose reuse would need an order between the threads that this test must not give.
        static inline std::atomic<bool> ended = false;
    };

    static Task<std::string> write() {
        co_await Elsewhere();
        co_return std::string(64, 'a');
    }

    static Task<std::size_t> read() {
        const auto text = co_await write();
        co_return text.size();
    }

    static void continuesWithWhatAnotherThreadWrote() {
        for (int round = 0; round < 100; ++round) {
            check(begin(read(), {}).get() == 64, __LINE__);
        }
    }

    // The other thread answers as soon as it hears the question, which is often before the task has suspended.
    static void answersWhileTheTaskSuspends(bool queued) {
        constexpr int rounds = 2000;
        Worker service;
        Worker worker;
        // clang-format off
        const Ask ask = [&service](std::string text, Completion<std::string> completion) {
            const auto held = std::make_shared<Completion<std::string>>(std::move(completion));
            service.post([held, text] { (void)held->complete(text); });
        };
        // clang-format on
        auto total = begin(relayMany(ask, rounds, queued ? worker.id() : std::thread::id()), queued ? worker.executor() : TaskExecutor());
        check(total.get() == rounds, __LINE__);
    }

    static Task<std::size_t> relayOnce(Guard, Ask ask) { co_return co_await relay(ask); }

    // The cancellation comes a little later in each round, so it also falls between the moment the task looks for one and the moment its wait can be stopped. A task that misses it waits forever.
    static void cancelsWhileTheTaskSuspends() {
        Worker worker;

        for (int round = 0; round < 3000; ++round) {
            std::optional<Completion<std::string>> asked;
            std::atomic<bool> waiting = false;
            std::binary_semaphore gone{0};
            // clang-format off
            const Ask ask = [&](std::string, Completion<std::string> completion) {
                asked.emplace(std::move(completion));
                waiting = true;
            };
            // clang-format on
            auto page = begin(relayOnce(Guard(gone), ask), worker.executor());

            while (!waiting) {
                std::this_thread::yield();
            }

            for (int pause = 0; pause < round % 100 * 10; ++pause) {
                (void)waiting.load();
            }

            check(page.cancel() == Status::Ok, __LINE__);
            gone.acquire();
            check(asked->cancelled(), __LINE__);
        }
    }

    // The second question has no answer, so the call always ends as cancelled, wherever the cancellation finds the task.
    static void cancelsWhileTheAnswerArrives(bool queued) {
        Worker service;
        Worker worker;

        for (int round = 0; round < 1000; ++round) {
            std::mutex mutex;
            std::deque<Completion<std::string>> asked;
            std::binary_semaphore waiting{0};
            std::binary_semaphore gone{0};
            std::latch ready(2);
            // clang-format off
            const Ask ask = [&](std::string, Completion<std::string> completion) {
                {
                    const std::lock_guard lock(mutex);
                    asked.push_back(std::move(completion));
                }

                waiting.release();
            };
            // clang-format on
            auto page = begin(relayTwice(Guard(gone), ask), queued ? worker.executor() : TaskExecutor());
            waiting.acquire();
            std::binary_semaphore answered{0};
            // clang-format off
            service.post([&] {
                std::unique_lock lock(mutex);
                const auto first = std::move(asked.front());
                asked.pop_front();
                lock.unlock();
                ready.arrive_and_wait();
                (void)first.complete(std::string("a"));
                answered.release();
            });
            // clang-format on
            ready.arrive_and_wait();
            check(page.cancel() == Status::Ok, __LINE__);
            answered.acquire();
            gone.acquire();

            try {
                (void)page.get();
                check(false, __LINE__);
            } catch (const RuntimeError& error) {
                check(error.status() == Status::Cancelled, __LINE__);
            }

            for (const auto& late : asked) {
                check(late.cancelled(), __LINE__);
            }
        }
    }
};

}  // namespace polyglue::test

int main() {
    polyglue::test::TaskRacesTest::run();
    return 0;
}
