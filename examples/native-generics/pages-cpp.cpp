#include <directory/Directory.hpp>
#include <directory/Page.hpp>
#include <directory/Pair.hpp>
#include <directory/Report.hpp>
#include <directory/Status.hpp>
#include <directory/UserPage.hpp>
#include <directory/User.hpp>

#include <polyglue/service-registry.hpp>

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
    Page<User> users(int32_t page) override { return {{User{1, "Ana"}, User{2, "Bob"}}, page, 2}; }
    Page<std::string> labels() override { return {.items = {"a", "", "c"}, .total = 3}; }
    Pair<Status, User> pair(Pair<User, Status> left) override { return {left.second, left.first}; }
    directory::Report report(directory::Report input) override { return input; }
};

}  // namespace directory::check

using directory::check::Directory;

// Concrete instances use C++ template specializations, so Page<User> and Page<Page<int32_t>> are native types.
int main() {
    polyglue::ServiceRegistry::set<directory::Directory>(std::make_shared<Directory>());

    {
        const auto service = polyglue::ServiceRegistry::get<directory::Directory>();
        const directory::UserPage page = service->users(4);
        CHECK(page.page == 4 && page.total == 2 && page.items.size() == 2 && page.items[1].name == "Bob");

        const auto labels = service->labels();
        CHECK(labels.page == 1 && labels.items == (std::vector<std::string>{"a", "", "c"}));

        const auto swapped = service->pair({User{9, "Eve"}, Status::Blocked});
        CHECK(swapped.first == Status::Blocked && swapped.second.id == 9 && swapped.second.name == "Eve");

        const Page<Page<int32_t>> nested{{{{1, 2}, 1, 2}, {{}, 9, 0}}, 1, 2};
        const directory::Report report{{{Status::Active, Status::Blocked}, 1, 2}, Page<User>{{User{3, "Zoe"}}, 5, 1}, nested};
        const auto copy = service->report(report);
        CHECK(copy.statuses.items == (std::vector<Status>{Status::Active, Status::Blocked}));
        CHECK(copy.latest && copy.latest->page == 5 && copy.latest->items[0].name == "Zoe");
        CHECK(copy.nested.items.size() == 2 && copy.nested.items[0].items == (std::vector<int32_t>{1, 2}) && copy.nested.items[1].page == 9);
    }

    polyglue::ServiceRegistry::clear<directory::Directory>();
    std::puts("C++ generics passed");
}
