#ifndef CHECKS_CPP_LIBRARY_HPP
#define CHECKS_CPP_LIBRARY_HPP

#include <polyglue-native.hpp>

#include <algorithm>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace app::checks {

class CppLibrary final : public Library {
   public:
    // The arranged shelf has a marked label, its books, slots and rows in reverse order and every row reversed.
    Shelf arrange(Shelf shelf) override {
        std::reverse(shelf.books.begin(), shelf.books.end());
        std::reverse(shelf.slots.begin(), shelf.slots.end());
        std::reverse(shelf.grid.begin(), shelf.grid.end());

        for (auto& row : shelf.grid) {
            std::reverse(row.begin(), row.end());
        }

        return Shelf{shelf.label + "!", shelf.books, shelf.slots, shelf.grid};
    }

    std::set<int64_t> merge(std::set<int64_t> left, std::set<int64_t> right) override {
        left.insert(right.begin(), right.end());
        return left;
    }

    // The newest id is the greatest in network byte order, so it proves the 16 bytes arrive in order.
    polyglue::Uuid newest(std::set<polyglue::Uuid> ids, polyglue::Uuid latest) override {
        ids.insert(latest);
        return *ids.rbegin();
    }

    std::map<std::string, Book> index(std::vector<Book> books) override {
        std::map<std::string, Book> result;

        for (auto& book : books) {
            result.emplace(book.title, book);
        }

        return result;
    }

    std::map<Mode, int32_t> count(std::set<Mode> modes) override {
        std::map<Mode, int32_t> result;

        for (const auto mode : modes) {
            result.emplace(mode, static_cast<int32_t>(mode));
        }

        return result;
    }

    std::string find(int32_t code) override {
        return "code-" + std::to_string(code);
    }

    int32_t find(std::string title) override {
        return static_cast<int32_t>(title.size());
    }
};

}  // namespace app::checks

#endif
