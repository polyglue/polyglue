#include <atomic>
#include <cstdlib>
#include <polyglue/dart-provider.hpp>
#include <thread>

namespace polyglue::test {

// Two isolates call each other at the same time, and each call calls back into the isolate that waits for it. A waiting isolate that left its own queue alone would hang both.
class DartCrossingTest {
   public:
    static bool run() {
        dart::Vm vm;

        if (!dart::Vm::resolve(&api, vm)) {
            return false;
        }

        Isolate first(vm);
        Isolate second(vm);
        first.other = &second;
        second.other = &first;
        std::thread thread([&second] { second.live(); });
        first.live();
        thread.join();
        return first.answered == calls && second.answered == calls;
    }

   private:
    static constexpr int calls = 20000;
    static constexpr std::uint32_t outward = 1;
    static constexpr std::uint32_t back = 2;

    struct Entry {
        const char* name;
        void (*function)();
    };

    struct Api {
        int major;
        int minor;
        const Entry* functions;
    };

    // The part of a Dart isolate that the support sees: a queue that its own thread runs, and Dart code that calls the other isolate.
    class Isolate {
       public:
        explicit Isolate(const dart::Vm& vm) : attachment(enter(vm), invoke, notify), provider(&attachment, 1) {}

        void live() {
            current = this;

            for (int call = 0; call < calls; ++call) {
                answered += this->call(outward) == Status::Cancelled ? 1 : 0;
                runJobs();
            }

            finished.store(true, std::memory_order_release);

            while (!other->finished.load(std::memory_order_acquire)) {
                runJobs();
                std::this_thread::yield();
            }

            runJobs();
        }

        static void* running() {
            return current;
        }

        dart::Attachment attachment;
        dart::Provider provider;
        Isolate* other = nullptr;
        int answered = 0;

       private:
        // The attachment asks the VM which isolate the thread runs when it is created.
        const dart::Vm& enter(const dart::Vm& vm) {
            current = this;
            return vm;
        }

        static Status POLYGLUE_CALL invoke(std::uint32_t, std::uint32_t operation, const std::uint64_t*, const detail::ByteValues*, std::uint64_t*, detail::ByteValues*, abi::ErrorDetails**) {
            return operation == outward ? current->call(back) : Status::Cancelled;
        }

        static void POLYGLUE_CALL notify(std::uint32_t) {}

        Status call(std::uint32_t operation) {
            const dart::Entry entry(&attachment);
            return other->provider.call(operation, {}, {}, nullptr, nullptr, nullptr, "cross");
        }

        void runJobs() {
            while (auto* job = attachment.takeJob()) {
                const auto status = attachment.invoke(job->key(), job->operation(), job->inputView(), job->inputValuesView(), job->output(), job->outputValues(), job->details());
                // The waiting caller owns the job and destroys it once it is signalled.
                attachment.retire(job);
                attachment.discardPending();
                job->waiter()->signal(status);
            }
        }

        inline static thread_local Isolate* current = nullptr;
        std::atomic<bool> finished{false};
    };

    static void* currentIsolate() {
        return Isolate::running();
    }

    static std::int64_t mainPort() {
        return 0;
    }

    static bool ownsIsolate(std::int64_t) {
        return false;
    }

    // No isolate is pinned to a thread here, so no call enters one.
    static void enterIsolate(void*) {
        std::abort();
    }

    static void exitIsolate() {
        std::abort();
    }

    inline static const Entry functions[] = {
        {"Dart_CurrentIsolate", reinterpret_cast<void (*)()>(currentIsolate)},
        {"Dart_GetMainPortId", reinterpret_cast<void (*)()>(mainPort)},
        {"Dart_GetCurrentThreadOwnsIsolate", reinterpret_cast<void (*)()>(ownsIsolate)},
        {"Dart_EnterIsolate", reinterpret_cast<void (*)()>(enterIsolate)},
        {"Dart_ExitIsolate", reinterpret_cast<void (*)()>(exitIsolate)},
        {nullptr, nullptr},
    };
    inline static const Api api{2, 0, functions};
};

}  // namespace polyglue::test

int main() {
    return polyglue::test::DartCrossingTest::run() ? EXIT_SUCCESS : EXIT_FAILURE;
}
