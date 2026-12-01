#include "polyglue-native.hpp"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
#include <type_traits>
#include <vector>

#define CHECK(condition)                                                                 \
    do {                                                                                 \
        if (!(condition)) {                                                              \
            std::fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            std::abort();                                                                \
        }                                                                                \
    } while (0)

using directory::Page;
using directory::Pair;
using directory::Status;
using directory::User;

namespace directory::check {

// The alias names the same instance, so no second record exists.
static_assert(std::is_same_v<directory::UserPage, Page<User>>);

class Directory final : public directory::Directory {
   public:
    Page<User> users(int32_t page) override { return Page<User>({User{1, "Ana"}, User{2, "Bob"}}, 2, page); }
    Page<std::string> labels() override { return Page<std::string>({"a", "", "c"}, 3); }
    Pair<Status, User> pair(Pair<User, Status> left) override { return {left.second, left.first}; }
    directory::Report report(directory::Report input) override { return input; }
};

}  // namespace directory::check

using directory::check::Directory;

// Concrete instances use C++ template specializations, so Page<User> and Page<Page<int32_t>> are native types.
int main() {
    polyglue_token context{};
    polyglue_token owner{};
    CHECK(polyglue_context_open(&context) == POLYGLUE_OK);
    auto implementation = std::unique_ptr<directory::Directory>(std::make_unique<Directory>());
    CHECK(directory::Directory::bind(context, implementation, &owner) == POLYGLUE_OK);

    {
        const auto service = directory::Directory::connect(owner);
        const directory::UserPage page = service->users(4);
        CHECK(page.page == 4 && page.total == 2 && page.items.size() == 2 && page.items[1].name == "Bob");

        const auto labels = service->labels();
        CHECK(labels.page == 1 && labels.items == (std::vector<std::string>{"a", "", "c"}));

        const auto swapped = service->pair({User{9, "Eve"}, Status::Blocked});
        CHECK(swapped.first == Status::Blocked && swapped.second.id == 9 && swapped.second.name == "Eve");

        const directory::Report report{Page<Status>({Status::Active, Status::Blocked}, 2), Page<User>({User{3, "Zoe"}}, 1, 5), Page<Page<int32_t>>({Page<int32_t>({1, 2}, 2), Page<int32_t>({}, 0, 9)}, 2)};
        const auto copy = service->report(report);
        CHECK(copy.statuses.items == (std::vector<Status>{Status::Active, Status::Blocked}));
        CHECK(copy.latest && copy.latest->page == 5 && copy.latest->items[0].name == "Zoe");
        CHECK(copy.nested.items.size() == 2 && copy.nested.items[0].items == (std::vector<int32_t>{1, 2}) && copy.nested.items[1].page == 9);
    }

    CHECK(polyglue_provider_release(owner) == POLYGLUE_OK);
    CHECK(polyglue_context_close(context) == POLYGLUE_OK && polyglue_context_release(context) == POLYGLUE_OK);
    std::puts("C++ generics passed");
}
