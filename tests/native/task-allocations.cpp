#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <functional>
#include <memory>
#include <new>
#include <optional>
#include <polyglue/async-abi.hpp>
#include <polyglue/async-callback.hpp>
#include <polyglue/runtime-error.hpp>
#include <polyglue/task.hpp>
#include <string>
#include <utility>

namespace polyglue::test {

// Fails each allocation of a task in turn. The caller always hears an answer, and nothing the task holds stays behind.
class TaskAllocationsTest {
   public:
    static inline int allocationsBeforeFailure = -1;

    static void run() {
        // The first call creates what the process keeps.
        check(!fails(-1, false) && !fails(-1, true), __LINE__);

        for (const bool queued : {false, true}) {
            int position = 0;

            while (fails(position, queued)) {
                ++position;
            }

            // A task that starts, asks twice and answers allocates more often than this.
            check(position > 10, __LINE__);
        }
    }

   private:
    using Ask = AsyncCallback<int(int)>;

    static void check(bool condition, int line) {
        if (!condition) {
            allocationsBeforeFailure = -1;
            std::fprintf(stderr, "Task allocations failed at line %d\n", line);
            std::abort();
        }
    }

    static Task<int> relay(std::shared_ptr<int> held, Ask ask) { co_return *held + co_await ask(1); }

    static Task<int> relayTwice(std::shared_ptr<int> held, Ask ask) {
        const auto first = co_await relay(held, ask);
        co_return first + co_await relay(held, ask);
    }

    // Runs what the executor holds and answers every question until the task ends.
    static void answerAll(std::optional<Completion<int>>& asked, std::function<void()>& next) {
        while (next || asked) {
            if (next) {
                std::exchange(next, nullptr)();
                continue;
            }

            const auto question = std::move(*asked);
            asked.reset();
            (void)question.complete(1);
        }
    }

    // Runs one task with one failing allocation. True when that allocation happened.
    static bool fails(int position, bool queued) {
        const auto held = std::make_shared<int>(3);
        std::optional<Completion<int>> asked;
        std::function<void()> next;
        // clang-format off
        const Ask ask = [&asked](int, Completion<int> completion) { asked.emplace(std::move(completion)); };
        const TaskExecutor executor = queued ? TaskExecutor([&next](std::function<void()> work) { next = std::move(work); }) : TaskExecutor();
        // clang-format on
        std::optional<int> answer;
        auto failure = Status::Ok;
        allocationsBeforeFailure = position;

        try {
            // clang-format off
            auto page = detail::AsyncAbi::run<int>("shop.Loader.load", [&held, &ask, &executor](Completion<int> completion) { relayTwice(held, ask).start(std::move(completion), executor); });
            // clang-format on

            answerAll(asked, next);
            answer = page.get();
        } catch (const RuntimeError& error) {
            failure = error.status();
        } catch (const std::bad_alloc&) {
            failure = Status::ResourceExhausted;
        }

        const bool reached = position >= 0 && allocationsBeforeFailure < 0;
        allocationsBeforeFailure = -1;

        // A caller that lost its future leaves the task waiting for its answer.
        answerAll(asked, next);
        check(held.use_count() == 1, __LINE__);
        check(reached ? failure == Status::ResourceExhausted || answer == 8 : answer == 8, __LINE__);
        return reached;
    }
};

}  // namespace polyglue::test

using polyglue::test::TaskAllocationsTest;

void* operator new(std::size_t size) {
    if (TaskAllocationsTest::allocationsBeforeFailure >= 0 && TaskAllocationsTest::allocationsBeforeFailure-- == 0) {
        throw std::bad_alloc();
    }

    auto* memory = std::malloc(size == 0 ? 1 : size);

    if (memory == nullptr) {
        throw std::bad_alloc();
    }

    return memory;
}

void operator delete(void* memory) noexcept {
    std::free(memory);
}

void operator delete(void* memory, std::size_t) noexcept {
    std::free(memory);
}

int main() {
    TaskAllocationsTest::run();
    return 0;
}
