#include <cstdint>
#include <cstdlib>
#include <polyglue/dart-provider.hpp>
#include <vector>

namespace polyglue::test {

// Two isolates are pinned to one thread, as the engines of a Flutter app are. A call reaches an isolate at once when the thread runs none, or when it is inside a native call of the other one, and the thread then runs the same isolate as before.
class DartVisitTest {
   public:
    static bool run() {
        dart::Vm vm;

        if (!dart::Vm::resolve(&api, vm)) {
            return false;
        }

        Isolate first(vm, 1);
        Isolate second(vm, 2);
        current = 0;

        if (first.provider.call(answer, {}, {}, nullptr, nullptr, nullptr, "idle") != Status::Cancelled || current != 0) {
            return false;
        }

        // The first isolate calls the second one, which calls the first one again before it returns.
        current = 1;
        target = &second;
        back = &first;
        {
            const dart::Entry entry(&first.attachment);

            if (second.provider.call(outward, {}, {}, nullptr, nullptr, nullptr, "nested") != Status::Cancelled || current != 1) {
                return false;
            }
        }

        // The thread runs an isolate outside a native call that it started, as a finalizer does.
        const auto refused = second.provider.call(answer, {}, {}, nullptr, nullptr, nullptr, "finalizer") == Status::InvalidState && first.provider.call(answer, {}, {}, nullptr, nullptr, nullptr, "finalizer") == Status::InvalidState;
        return refused && current == 1 && visited == std::vector<std::intptr_t>{1, 2, 1};
    }

   private:
    static constexpr std::uint32_t outward = 1;
    static constexpr std::uint32_t answer = 2;

    struct Entry {
        const char* name;
        void (*function)();
    };

    struct Api {
        int major;
        int minor;
        const Entry* functions;
    };

    struct Isolate {
        Isolate(const dart::Vm& vm, std::intptr_t identity) : attachment(enter(vm, identity), invoke, notify), provider(&attachment, 1) {}

        // The attachment asks the VM which isolate the thread runs when it is created.
        static const dart::Vm& enter(const dart::Vm& vm, std::intptr_t identity) {
            current = identity;
            return vm;
        }

        dart::Attachment attachment;
        dart::Provider provider;
    };

    static Status POLYGLUE_CALL invoke(std::uint32_t, std::uint32_t operation, const std::uint64_t*, const detail::ByteValues*, std::uint64_t*, detail::ByteValues*, abi::ErrorDetails**) {
        visited.push_back(current);

        if (operation == answer) {
            return Status::Cancelled;
        }

        const dart::Entry entry(&target->attachment);
        return back->provider.call(answer, {}, {}, nullptr, nullptr, nullptr, "back");
    }

    static void POLYGLUE_CALL notify(std::uint32_t) {}

    static void* currentIsolate() {
        return reinterpret_cast<void*>(current);
    }

    static std::int64_t mainPort() {
        return current;
    }

    static bool ownsIsolate(std::int64_t) {
        return true;
    }

    // The VM aborts when a thread enters an isolate while it runs another one, or leaves none.
    static void enterIsolate(void* isolate) {
        if (current != 0) {
            std::abort();
        }

        current = reinterpret_cast<std::intptr_t>(isolate);
    }

    static void exitIsolate() {
        if (current == 0) {
            std::abort();
        }

        current = 0;
    }

    inline static std::intptr_t current = 0;
    inline static Isolate* target = nullptr;
    inline static Isolate* back = nullptr;
    inline static std::vector<std::intptr_t> visited;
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
    return polyglue::test::DartVisitTest::run() ? EXIT_SUCCESS : EXIT_FAILURE;
}
