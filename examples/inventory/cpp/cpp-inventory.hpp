#ifndef INVENTORY_CPP_INVENTORY_HPP
#define INVENTORY_CPP_INVENTORY_HPP

#include <inventory/Auditor.hpp>
#include <inventory/FieldValue.hpp>
#include <inventory/InventoryBinding.hpp>
#include <inventory/Inventory.hpp>
#include <inventory/Item.hpp>
#include <inventory/Kind.hpp>
#include <inventory/PolyGlueValue.hpp>
#include <inventory/ServiceRegistry.hpp>
#include <inventory/Shelf.hpp>

#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <utility>

namespace app::inventory {

class CppInventory final : public Inventory {
   public:
    // Each tag is negated, so the caller sees every key was decoded and encoded again.
    std::set<int32_t> tags(std::set<int32_t> values) override {
        std::set<int32_t> result;

        for (const auto value : values) {
            result.insert(-value);
        }

        return result;
    }

    std::set<Kind> kinds(std::set<Kind> values) override {
        values.insert(Kind::Part);
        return values;
    }

    std::set<bool> switches(std::set<bool> values) override {
        std::set<bool> result;

        for (const auto value : values) {
            result.insert(!value);
        }

        return result;
    }

    // Each item gains one unit, and a new entry proves the map was rebuilt in C++.
    std::map<std::string, Item> stock(std::map<std::string, Item> values) override {
        for (auto& [name, item] : values) {
            item.count += 1;
        }

        values.emplace("spare", Item{"spare", 0});
        return values;
    }

    Shelf shelf(Shelf value) override {
        value.labels.insert("checked");
        value.kinds.insert(Kind::Tool);

        for (auto& [name, item] : value.stock) {
            item.name = name + " item";
        }

        return value;
    }

    // Each group gains its own size as a member.
    std::map<std::string, std::set<uint64_t>> groups(std::map<std::string, std::set<uint64_t>> values) override {
        for (auto& [name, members] : values) {
            members.insert(members.size());
        }

        return values;
    }

    std::optional<std::set<std::string>> maybe(std::optional<std::set<std::string>> values) override {
        if (!values) {
            return std::set<std::string>{"empty"};
        }

        if (values->empty()) {
            return std::nullopt;
        }

        return values;
    }

    // The auditor in another language receives nested maps and sets and answers with a set of names.
    std::set<std::string> visit(std::shared_ptr<Auditor> auditor) override {
        std::map<std::string, std::set<uint64_t>> groups{{"north", {1, 2}}, {"south", {}}, {"west", {UINT64_MAX}}};
        return auditor->visit(std::move(groups));
    }

    std::string find(int32_t id) override {
        return "id " + std::to_string(id);
    }

    std::string find(std::string name) override {
        return "name " + name;
    }

    std::string find(Kind kind, std::optional<int32_t> limit) override {
        return std::string(kind == Kind::Tool ? "tool" : "part") + " limit " + (limit ? std::to_string(*limit) : std::string("none"));
    }

    std::string names(FieldValue field, PolyGlueValue value, ServiceRegistry registry, InventoryBinding binding) override {
        return std::to_string(field.value + value.value + registry.size) + " " + binding.label;
    }
};

}  // namespace app::inventory

#endif
