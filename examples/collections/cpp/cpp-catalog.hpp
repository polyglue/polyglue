#ifndef COLLECTIONS_CPP_CATALOG_HPP
#define COLLECTIONS_CPP_CATALOG_HPP

#include <collections/Availability.hpp>
#include <collections/Catalog.hpp>
#include <collections/Item.hpp>
#include <collections/Reader.hpp>
#include <collections/Relay.hpp>
#include <collections/Sharing.hpp>
#include <collections/Shelf.hpp>
#include <collections/Sorter.hpp>

#include <algorithm>
#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "cpp-reader.hpp"

namespace app::collections {

class CppCatalog final : public Catalog {
   public:
    std::vector<Availability> availabilities(std::vector<Availability> input) override {
        std::reverse(input.begin(), input.end());
        return input;
    }

    // Each grant also allows reading, so the caller sees every element was decoded and encoded again.
    std::vector<Sharing> sharing(std::vector<Sharing> input) override {
        for (auto& item : input) {
            item = Sharing::fromBits(item.bits() | Sharing::Read.bits());
        }

        return input;
    }

    Shelf shelf(std::string label, std::vector<Item> items) override {
        const auto count = static_cast<int32_t>(items.size());
        return Shelf{std::move(label), std::move(items), {count, std::nullopt, -count}, {{1}, {}, {2, 3}}, {Sharing::Read, Sharing::Write}};
    }

    int32_t count(Shelf shelf) override {
        auto total = static_cast<int32_t>(shelf.items.size());

        for (const auto& item : shelf.items) {
            total += static_cast<int32_t>(item.availabilities.size()) + (item.weight ? 1 : 0);
        }

        for (const auto& spot : shelf.spots) {
            total += spot.value_or(0);
        }

        for (const auto& row : shelf.grid) {
            total += static_cast<int32_t>(row.size());
        }

        return total + static_cast<int32_t>(shelf.sharing.size());
    }

    std::vector<std::shared_ptr<Reader>> readers(int32_t count) override {
        std::vector<std::shared_ptr<Reader>> result;

        for (int32_t index = 0; index < count; ++index) {
            result.push_back(std::make_shared<CppReader>("reader " + std::to_string(index)));
        }

        return result;
    }

    std::vector<std::string> names(std::vector<std::shared_ptr<Reader>> readers) override {
        std::vector<std::string> result;

        for (const auto& reader : readers) {
            result.push_back(reader->name());
        }

        return result;
    }

    std::vector<Item> sortWith(std::shared_ptr<Sorter> sorter, std::vector<Item> items) override {
        return sorter->sort(std::move(items));
    }

    // C++ hands new readers to the relay and reads the names of the readers it returns.
    std::vector<std::string> relay(std::shared_ptr<Relay> relay, int32_t count) override {
        return names(relay->pass(readers(count)));
    }

    // A value that the enum does not declare fails before it reaches the caller.
    std::vector<Availability> undeclared() override {
        return {Availability::Ready, static_cast<Availability>(99)};
    }
};

}  // namespace app::collections

#endif
