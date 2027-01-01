#include "cpp-bookshelf.hpp"

#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <stdexcept>
#include <vector>

namespace app::checks {

// C++ checks a bookshelf implemented in another language: lists of records, optional and nested elements, sets, maps and renamed overloads cross in both directions.
class BookshelfVerification {
   public:
    static int32_t run(const std::shared_ptr<Bookshelf>& other) {
        const Book first{"Dune", {"classic", "sf"}, {{"ana", 5}, {"bob", 3}}, std::string("worn")};
        const Book second{"Emma", {}, {}, std::nullopt};
        const auto arranged = other->arrange(Shelf{"top", {first, second}, {1, std::nullopt, 3}, {{1, 2}, {3}}});

        if (arranged.label != "top!" || arranged.books.size() != 2 || arranged.books[0].title != "Emma" || arranged.books[1].tags != first.tags || arranged.books[1].ratings != first.ratings || arranged.books[1].note != first.note) {
            throw std::runtime_error("arranged books differ");
        }

        if (arranged.slots != std::vector<std::optional<int32_t>>{3, std::nullopt, 1} || arranged.grid != std::vector<std::vector<int32_t>>{{3}, {2, 1}}) {
            throw std::runtime_error("arranged slots or rows differ");
        }

        const auto smallest = std::numeric_limits<int64_t>::min();
        const auto merged = other->merge({smallest, 1}, {1, 2});
        const auto indexed = other->index({first, second});
        const auto counted = other->count({Availability::On, Availability::Auto});

        if (merged != std::set<int64_t>{smallest, 1, 2} || indexed.size() != 2 || indexed.at("Dune").ratings.at("ana") != 5 || counted != std::map<Availability, int32_t>{{Availability::On, 1}, {Availability::Auto, -7}}) {
            throw std::runtime_error("sets or maps differ");
        }

        if (other->find(7) != "code-7" || other->find(std::string("Emma")) != 4) {
            throw std::runtime_error("renamed overloads differ");
        }

        const auto low = polyglue::Uuid::parse("00000000-0000-4000-8000-0000000000ff");
        const auto high = polyglue::Uuid::parse("ff000000-0000-4000-8000-000000000001");

        if (!low || !high || other->newest({*low, *high}, *low) != *high) {
            throw std::runtime_error("uuid values differ");
        }

        return 7;
    }
};

}  // namespace app::checks

std::shared_ptr<app::checks::Bookshelf> app::checks::Bookshelf::create() {
    return std::make_shared<CppBookshelf>();
}

int32_t app::checks::Bookshelf::verify(std::shared_ptr<Bookshelf> other) {
    return BookshelfVerification::run(other);
}
