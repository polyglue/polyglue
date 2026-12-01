#include "polyglue-native.hpp"

#include <polyglue/service-registry.hpp>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>

#define CHECK(condition)                                                                 \
    do {                                                                                 \
        if (!(condition)) {                                                              \
            std::fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            std::abort();                                                                \
        }                                                                                \
    } while (0)

namespace outcomes::check {

// The judge adds the points, the note length and 100 for a finished task, and subtracts each failure code.
class Judge final : public outcomes::Judge {
   public:
    int32_t score(polyglue::Result<int32_t, outcomes::Fault> points, polyglue::Result<outcomes::Note, outcomes::Fault> note, polyglue::Result<void, outcomes::Fault> done) override {
        int32_t total = points.isSuccess() ? points.value() : -static_cast<int32_t>(points.error());
        total += note.isSuccess() ? static_cast<int32_t>(note.value().text.size()) : -static_cast<int32_t>(note.error());
        total += done.isSuccess() ? 100 : -static_cast<int32_t>(done.error());
        return total;
    }
};

}  // namespace outcomes::check

// Business results cross the C ABI as arguments in both directions, success and failure alike.
int main() {
    polyglue::ServiceRegistry::set<outcomes::Judge>(std::make_shared<outcomes::check::Judge>());

    {
        const auto judge = polyglue::ServiceRegistry::get<outcomes::Judge>();
        CHECK(judge->score(polyglue::Result<int32_t, outcomes::Fault>::success(7), polyglue::Result<outcomes::Note, outcomes::Fault>::success(outcomes::Note{"four"}), polyglue::Result<void, outcomes::Fault>::success()) == 111);
        CHECK(judge->score(polyglue::Result<int32_t, outcomes::Fault>::failure(outcomes::Fault::Gone), polyglue::Result<outcomes::Note, outcomes::Fault>::failure(outcomes::Fault::Busy), polyglue::Result<void, outcomes::Fault>::failure(outcomes::Fault::Gone)) == -5);
    }

    polyglue::ServiceRegistry::clear<outcomes::Judge>();
    std::puts("C++ result parameters passed");
}
