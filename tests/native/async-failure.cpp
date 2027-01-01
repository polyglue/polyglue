#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <optional>
#include <polyglue/async-abi.hpp>
#include <polyglue/async-completion.hpp>
#include <polyglue/failure.hpp>
#include <polyglue/runtime-error.hpp>
#include <polyglue/status.hpp>
#include <stdexcept>
#include <string>
#include <utility>

namespace polyglue::test {

// A failed async call tells its caller which operation failed, in which phase and why, whether it fails at once, later or through another future.
class AsyncFailureTest {
   public:
    static void run() {
        // clang-format off
        auto refused = detail::AsyncAbi::run<std::int32_t>("geo.Planner.send", [](Completion<std::int32_t>) { throw refusal(); });
        check(read(refused) == "geo.Courier.deliver|conversion|Too far", __LINE__);

        auto broken = detail::AsyncAbi::run<std::int32_t>("geo.Planner.send", [](Completion<std::int32_t>) { throw std::runtime_error("No courier"); });
        check(read(broken) == "geo.Planner.send|provider|No courier", __LINE__);

        std::optional<Completion<std::int32_t>> held;
        auto later = detail::AsyncAbi::run<std::int32_t>("geo.Planner.send", [&held](Completion<std::int32_t> completion) { held.emplace(std::move(completion)); });
        auto forwarded = detail::AsyncAbi::run<std::int32_t>("geo.Desk.plan", [&later](Completion<std::int32_t> completion) { detail::AsyncAbi::forward(std::move(later), std::move(completion)); });
        // clang-format on
        check(detail::AsyncAbi::fail(*held, refusal()) == Status::Ok, __LINE__);
        held.reset();
        check(read(forwarded) == "geo.Courier.deliver|conversion|Too far", __LINE__);
    }

   private:
    static RuntimeError refusal() { return detail::Failure::make(Status::ConversionFailed, "geo.Courier.deliver", "conversion", "Too far"); }

    static std::string read(Future<std::int32_t>& future) {
        try {
            (void)future.get();
        } catch (const RuntimeError& error) {
            return error.details().operation() + "|" + error.details().phase() + "|" + error.details().message();
        }

        return "";
    }

    static void check(bool condition, int line) {
        if (!condition) {
            std::fprintf(stderr, "async-failure failed at line %d\n", line);
            std::abort();
        }
    }
};

}  // namespace polyglue::test

int main() {
    polyglue::test::AsyncFailureTest::run();
    return 0;
}
