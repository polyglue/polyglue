#include <coroutine>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <exception>
#include <functional>
#include <memory>
#include <new>
#include <optional>
#include <polyglue/async-abi.hpp>
#include <polyglue/async-callback.hpp>
#include <polyglue/failure.hpp>
#include <polyglue/runtime-error.hpp>
#include <polyglue/task.hpp>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace polyglue::test {

// Tasks on one thread, so every order here is exact and the same test runs in WebAssembly.
class TaskTest {
   public:
    static void run() {
        returnsEveryKindOfValue();
        usesNoStackForTasksThatEndAtOnce();
        continuesAfterLateAnswers();
        keepsEveryFailure();
        failsInsideALoop();
        cancelsTheCallItWaitsFor();
        cancelsCallsThatStartAfterTheCancellation();
        cancelsAResultNobodyRead();
        staysOnItsExecutor();
        changesNoThreadBetweenTasks();
        keepsAnExecutorThatRunsAtOnce();
        endsBeforeItsCallerHears();
        neverRunsWithoutAStart();
        failsWhenTheExecutorRefuses();
        refusesASecondStop();
        refusesATaskThatAlreadyRan();
        freesADetachedTask();
        waitsForATimerOfTheApp();
    }

   private:
    using Ask = AsyncCallback<std::string(std::string)>;

    // Answers when the test says so, as a slow service does.
    class Desk {
       public:
        Ask ask() {
            // clang-format off
            return [this](std::string, Completion<std::string> completion) { storedWaiting.push_back(std::move(completion)); };
            // clang-format on
        }

        Completion<std::string> take() {
            check(!storedWaiting.empty(), __LINE__);
            auto next = std::move(storedWaiting.front());
            storedWaiting.pop_front();
            return next;
        }

        [[nodiscard]] std::size_t waiting() const { return storedWaiting.size(); }

       private:
        std::deque<Completion<std::string>> storedWaiting;
    };

    // An executor that runs its work when the test drains it, and knows whether the code that asks runs inside it.
    class Queue {
       public:
        TaskExecutor executor() {
            // clang-format off
            return [this](std::function<void()> work) { ++storedAccepted; storedWork.push_back(std::move(work)); };
            // clang-format on
        }

        void drain() {
            storedRunning = true;

            while (!storedWork.empty()) {
                const auto work = std::move(storedWork.front());
                storedWork.pop_front();
                work();
            }

            storedRunning = false;
        }

        [[nodiscard]] bool running() const { return storedRunning; }
        [[nodiscard]] int accepted() const { return storedAccepted; }

       private:
        std::deque<std::function<void()>> storedWork;
        bool storedRunning = false;
        int storedAccepted = 0;
    };

    // Moves only and has no default value.
    class Parcel {
       public:
        explicit Parcel(int weight) : storedWeight(std::make_unique<int>(weight)) {}
        [[nodiscard]] int weight() const { return *storedWeight; }

       private:
        std::unique_ptr<int> storedWeight;
    };

    // A coroutine type that is not a task.
    class Other {
       public:
        class promise_type {};
    };

    template <typename Value>
    static constexpr bool returnable = requires { typename Task<Value>; };

    template <typename Value>
    static constexpr bool awaitable = requires(Value&& value) { std::forward<Value>(value).operator co_await(); };

    template <typename Value>
    static constexpr bool detachable = requires(Value&& value) { std::forward<Value>(value).detach(); };

    template <typename Promise>
    static constexpr bool awaitedBy = requires(decltype(std::declval<Task<int>>().operator co_await()) wait, std::coroutine_handle<Promise> waiter) { wait.await_suspend(waiter); };

    static_assert(returnable<int> && returnable<void> && !returnable<int&>);
    static_assert(awaitable<Task<int>> && !awaitable<Task<int>&>);
    static_assert(detachable<Task<>> && !detachable<Task<>&> && !detachable<Task<int>>);
    static_assert(awaitedBy<Task<>::promise_type> && !awaitedBy<Other::promise_type>);

    static void check(bool condition, int line) {
        if (!condition) {
            std::fprintf(stderr, "Task failed at line %d\n", line);
            std::abort();
        }
    }

    template <typename T>
    static Future<T> begin(Task<T> task, TaskExecutor executor = {}) {
        // clang-format off
        return detail::AsyncAbi::run<T>("shop.Loader.load", [task = std::move(task), executor = std::move(executor)](Completion<T> completion) mutable { std::move(task).start(std::move(completion), std::move(executor)); });
        // clang-format on
    }

    template <typename T>
    static std::string failure(Future<T>& future) {
        try {
            (void)future.get();
        } catch (const RuntimeError& error) {
            return std::string(polyglue_status_name(error.status())) + "|" + error.details().operation() + "|" + error.details().phase() + "|" + error.what();
        }

        return "";
    }

    template <typename T>
    static Status status(Future<T>& future) {
        try {
            (void)future.get();
        } catch (const RuntimeError& error) {
            return error.status();
        }

        return Status::Ok;
    }

    static Task<int> number(int value) { co_return value; }

    static Task<std::int64_t> sum(int count) {
        std::int64_t total = 0;

        for (int index = 0; index < count; ++index) {
            total += co_await number(1);
        }

        co_return total;
    }

    static Task<int> depth(int level) {
        if (level == 0) {
            co_return 0;
        }

        co_return 1 + co_await depth(level - 1);
    }

    static Task<Parcel> pack(int weight) { co_return Parcel(weight); }

    static Task<> add(std::shared_ptr<int> total, int value) { *total += co_await number(value); }

    static Task<std::string> relay(Ask ask) { co_return co_await ask("page") + "!"; }

    // The first answer comes from a named future and the second one from a task.
    static Task<std::string> relayTwice(Ask ask) {
        auto pending = ask("first");
        const auto first = co_await pending;
        co_return first + co_await relay(ask);
    }

    static void returnsEveryKindOfValue() {
        const auto total = std::make_shared<int>(0);
        begin(add(total, 5)).get();
        check(*total == 5 && total.use_count() == 1, __LINE__);
        check(begin(pack(7)).get().weight() == 7, __LINE__);
        check(begin(depth(100)).get() == 100, __LINE__);
    }

    static void usesNoStackForTasksThatEndAtOnce() { check(begin(sum(1000000)).get() == 1000000, __LINE__); }

    static void continuesAfterLateAnswers() {
        Desk desk;
        auto page = begin(relayTwice(desk.ask()));
        check(desk.take().complete(std::string("a")) == Status::Ok, __LINE__);
        check(desk.take().complete(std::string("b")) == Status::Ok, __LINE__);
        check(page.get() == "ab!", __LINE__);
    }

    template <typename Failure>
    static Task<int> fail(Failure failure) {
        co_await number(1);
        throw failure;
    }

    static void keepsEveryFailure() {
        auto refused = begin(fail(detail::Failure::make(Status::ConversionFailed, "shop.Courier.deliver", "conversion", "Too far")));
        check(failure(refused) == std::string(polyglue_status_name(Status::ConversionFailed)) + "|shop.Courier.deliver|conversion|Too far", __LINE__);

        auto broken = begin(fail(std::runtime_error("The shelf is empty")));
        check(failure(broken) == std::string(polyglue_status_name(Status::ProviderFailed)) + "|shop.Loader.load|provider|The shelf is empty", __LINE__);

        auto exhausted = begin(fail(std::bad_alloc()));
        check(status(exhausted) == Status::ResourceExhausted, __LINE__);

        auto unknown = begin(fail(5));
        check(status(unknown) == Status::ProviderFailed, __LINE__);

        Desk desk;
        auto passed = begin(relay(desk.ask()));
        check(detail::AsyncAbi::fail(desk.take(), detail::Failure::make(Status::MissingService, "shop.Desk.ask", "call", "No desk")) == Status::Ok, __LINE__);
        check(failure(passed) == std::string(polyglue_status_name(Status::MissingService)) + "|shop.Desk.ask|call|No desk", __LINE__);
    }

    static Task<int> countFailures(Ask ask, int rounds) {
        int failures = 0;

        for (int round = 0; round < rounds; ++round) {
            try {
                (void)co_await ask("direct");
            } catch (const RuntimeError&) {
                ++failures;
            }

            try {
                (void)co_await relay(ask);
            } catch (const RuntimeError&) {
                ++failures;
            }
        }

        co_return failures;
    }

    // Emscripten builds some coroutines wrongly when an await that throws sits inside a loop.
    static void failsInsideALoop() {
        // clang-format off
        const Ask refuse = [](std::string, Completion<std::string> completion) { (void)completion.fail(Status::MissingService); };
        // clang-format on
        check(begin(countFailures(refuse, 3)).get() == 6, __LINE__);

        Desk desk;
        auto late = begin(countFailures(desk.ask(), 3));

        for (int answer = 0; answer < 6; ++answer) {
            (void)desk.take().fail(Status::MissingService);
        }

        check(late.get() == 6, __LINE__);
    }

    // Cleans up with a task after its call was cancelled, then asks again with the given callback and records what it heard.
    static Task<std::string> cleanUp(Ask ask, Ask askAgain, std::shared_ptr<std::string> log) {
        std::exception_ptr stopped;

        try {
            (void)co_await ask("page");
        } catch (const RuntimeError& error) {
            check(error.status() == Status::Cancelled, __LINE__);
            stopped = std::current_exception();
        }

        *log += "cleaned " + std::to_string(co_await number(1));

        try {
            (void)co_await askAgain("next");
        } catch (const RuntimeError& error) {
            check(error.status() == Status::Cancelled, __LINE__);
            *log += ", stopped";
        }

        std::rethrow_exception(stopped);
    }

    static void cancelsTheCallItWaitsFor() {
        Desk desk;
        auto page = begin(relay(desk.ask()));
        const auto asked = desk.take();
        bool told = false;
        // clang-format off
        check(asked.onCancel([&told] { told = true; }) == Status::Ok, __LINE__);
        // clang-format on
        check(!asked.cancelled() && page.cancel() == Status::Ok, __LINE__);
        check(asked.cancelled() && told && status(page) == Status::Cancelled, __LINE__);
    }

    static void cancelsCallsThatStartAfterTheCancellation() {
        Desk desk;
        const auto log = std::make_shared<std::string>();
        auto page = begin(cleanUp(desk.ask(), desk.ask(), log));
        const auto first = desk.take();
        check(page.cancel() == Status::Ok && first.cancelled(), __LINE__);
        check(desk.take().cancelled(), __LINE__);
        check(*log == "cleaned 1, stopped" && log.use_count() == 1, __LINE__);
        check(status(page) == Status::Cancelled, __LINE__);
    }

    static void cancelsAResultNobodyRead() {
        // clang-format off
        const Ask answer = [](std::string text, Completion<std::string> completion) { (void)completion.complete(std::move(text)); };
        // clang-format on
        Desk desk;
        const auto log = std::make_shared<std::string>();
        auto page = begin(cleanUp(desk.ask(), answer, log));
        check(page.cancel() == Status::Ok && *log == "cleaned 1, stopped", __LINE__);

        // The answer arrives first, and the cancellation comes while the task still waits for its turn.
        Queue queue;
        const auto late = std::make_shared<std::string>();
        auto queued = begin(cleanUp(desk.ask(), answer, late), queue.executor());
        queue.drain();
        (void)desk.take();
        check(desk.take().complete(std::string("done")) == Status::Ok, __LINE__);
        check(queued.cancel() == Status::Ok && late->empty(), __LINE__);
        queue.drain();
        check(*late == "cleaned 1, stopped", __LINE__);
    }

    // Records where each part runs: at the start, after an answer, after a failure and after a cancellation.
    static Task<> trace(Queue& queue, Ask ask, std::shared_ptr<std::vector<bool>> places) {
        places->push_back(queue.running());
        (void)co_await relay(ask);
        places->push_back(queue.running());

        for (int round = 0; round < 2; ++round) {
            try {
                (void)co_await relay(ask);
            } catch (const RuntimeError&) {
                places->push_back(queue.running());
            }
        }
    }

    static void staysOnItsExecutor() {
        Queue queue;
        Desk desk;
        const auto places = std::make_shared<std::vector<bool>>();
        auto traced = begin(trace(queue, desk.ask(), places), queue.executor());
        check(places->empty() && desk.waiting() == 0, __LINE__);
        queue.drain();
        (void)desk.take().complete(std::string("a"));
        check(places->size() == 1, __LINE__);
        queue.drain();
        (void)desk.take().fail(Status::MissingService);
        check(places->size() == 2, __LINE__);
        queue.drain();
        check(places->size() == 3 && traced.cancel() == Status::Ok && places->size() == 3, __LINE__);
        queue.drain();
        check(*places == std::vector<bool>{true, true, true, true} && places.use_count() == 1, __LINE__);
    }

    static void changesNoThreadBetweenTasks() {
        Queue queue;
        auto total = begin(sum(100), queue.executor());
        queue.drain();
        check(total.get() == 100 && queue.accepted() == 1, __LINE__);
    }

    // An executor that runs its work at once is still running when the task ends, so it must outlive that call.
    static void keepsAnExecutorThatRunsAtOnce() {
        Desk desk;
        auto token = std::make_shared<int>(0);
        const std::weak_ptr<int> alive = token;
        int calls = 0;
        // clang-format off
        const auto count = [&calls, &alive](const std::function<void()>& work) {
            work();
            check(!alive.expired(), __LINE__);
            ++calls;
        };
        auto page = begin(relay(desk.ask()), [count, token = std::move(token)](const std::function<void()>& work) { const auto run = count; run(work); });
        // clang-format on
        (void)desk.take().complete(std::string("a"));
        check(page.get() == "a!" && calls == 2 && alive.expired(), __LINE__);
    }

    static Task<int> hold(std::shared_ptr<int> held, Ask ask) {
        (void)co_await ask("page");
        co_return *held;
    }

    static void endsBeforeItsCallerHears() {
        Desk desk;
        const auto held = std::make_shared<int>(3);
        auto page = begin(hold(held, desk.ask()));
        long owners = 0;
        // clang-format off
        page.watch([&owners, &held] { owners = held.use_count(); });
        // clang-format on
        check(held.use_count() == 2, __LINE__);
        (void)desk.take().complete(std::string("a"));
        check(owners == 1 && page.get() == 3, __LINE__);

        auto refused = begin(hold(held, desk.ask()));
        // clang-format off
        refused.watch([&owners, &held] { owners = held.use_count() * 10; });
        // clang-format on
        (void)desk.take().fail(Status::MissingService);
        check(owners == 10 && status(refused) == Status::MissingService, __LINE__);
    }

    static void neverRunsWithoutAStart() {
        Desk desk;
        const auto held = std::make_shared<int>(3);

        {
            const auto unused = hold(held, desk.ask());
            check(held.use_count() == 2, __LINE__);
        }

        check(held.use_count() == 1 && desk.waiting() == 0, __LINE__);
    }

    static void failsWhenTheExecutorRefuses() {
        const TaskExecutor refuse = [](const std::function<void()>&) { throw std::runtime_error("The queue is closed"); };
        Desk desk;
        const auto held = std::make_shared<int>(3);
        auto page = begin(hold(held, desk.ask()), refuse);
        check(failure(page) == std::string(polyglue_status_name(Status::ProviderFailed)) + "|shop.Loader.load|provider|The queue is closed", __LINE__);
        check(held.use_count() == 1 && desk.waiting() == 0, __LINE__);

        try {
            add(held, 1).detach(refuse);
            check(false, __LINE__);
        } catch (const std::runtime_error&) {
            check(held.use_count() == 1 && *held == 3, __LINE__);
        }
    }

    // A task that could not hear a cancellation must not start.
    static void refusesASecondStop() {
        Desk desk;
        // clang-format off
        auto page = detail::AsyncAbi::run<std::string>("shop.Loader.load", [&desk](Completion<std::string> completion) {
            (void)completion.onCancel([] {});
            relay(desk.ask()).start(std::move(completion));
        });
        // clang-format on
        check(status(page) == Status::InvalidState && desk.waiting() == 0, __LINE__);
    }

    static Task<int> awaitTwice() {
        auto task = number(1);
        const auto first = co_await std::move(task);
        co_return first + co_await std::move(task);
    }

    static void refusesATaskThatAlreadyRan() {
        auto twice = begin(awaitTwice());
        check(status(twice) == Status::InvalidState, __LINE__);
    }

    static Task<> store(std::shared_ptr<std::string> target, Ask ask) { *target = co_await ask("page"); }

    static void freesADetachedTask() {
        Desk desk;
        Queue queue;
        const auto target = std::make_shared<std::string>();
        const auto token = std::make_shared<int>(0);
        // clang-format off
        store(target, desk.ask()).detach([token, executor = queue.executor()](std::function<void()> work) { executor(std::move(work)); });
        // clang-format on
        queue.drain();
        check(target.use_count() == 2, __LINE__);
        (void)desk.take().complete(std::string("done"));
        queue.drain();
        check(*target == "done" && target.use_count() == 1 && token.use_count() == 1, __LINE__);
    }

    static Task<> nap(AsyncCallback<void(std::int32_t)> wait) {
        co_await wait(1);
        co_await wait(60000);
    }

    // A completion is all a timer of the app needs to become a wait that a cancellation ends.
    static void waitsForATimerOfTheApp() {
        std::vector<std::int32_t> stopped;
        std::optional<Completion<void>> running;
        // clang-format off
        const AsyncCallback<void(std::int32_t)> wait = [&](std::int32_t milliseconds, Completion<void> completion) {
            (void)completion.onCancel([&stopped, milliseconds] { stopped.push_back(milliseconds); });
            running.emplace(std::move(completion));
        };
        // clang-format on
        auto napping = begin(nap(wait));
        const auto first = std::exchange(running, std::nullopt);
        check(first->complete() == Status::Ok && running.has_value(), __LINE__);
        check(napping.cancel() == Status::Ok && stopped == std::vector<std::int32_t>{60000}, __LINE__);
        check(status(napping) == Status::Cancelled, __LINE__);
    }
};

}  // namespace polyglue::test

int main() {
    polyglue::test::TaskTest::run();
    return 0;
}
