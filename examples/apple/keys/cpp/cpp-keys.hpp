#ifndef KEYS_CPP_KEYS_HPP
#define KEYS_CPP_KEYS_HPP

#include "polyglue-native.hpp"

#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace app::keys {

// The keys service changes every set and map it receives in a way the Swift check can predict, so a value that crossed unchanged is visible.
class CppKeys final : public Keys {
   public:
    std::set<std::string> words(std::set<std::string> input) override {
        input.insert("cpp");
        return input;
    }

    std::map<std::string, int64_t> totals(std::map<std::string, int64_t> input) override {
        for (auto& [name, total] : input) {
            total *= 2;
        }

        return input;
    }

    std::set<bool> switches(std::set<bool> input) override {
        std::set<bool> missing;

        for (const bool value : {false, true}) {
            if (!input.contains(value)) {
                missing.insert(value);
            }
        }

        return missing;
    }

    std::map<uint64_t, std::vector<std::string>> numbers(std::map<uint64_t, std::vector<std::string>> input) override {
        input[UINT64_MAX] = {"max", ""};
        return input;
    }

    Shelf shelf(Shelf input) override {
        input.labels.insert("shelf");
        input.counts["shelf"] = static_cast<int64_t>(input.labels.size());
        input.shades.insert(Shade::Dark);
        input.tags[INT32_MIN] = Tag{"lowest", -1};
        input.nested["sizes"] = {static_cast<int32_t>(input.nested.size()), INT32_MAX};
        return input;
    }

    std::vector<Shelf> shelves(std::vector<Shelf> input) override {
        for (auto& item : input) {
            item = shelf(std::move(item));
        }

        return input;
    }

    std::optional<std::set<int16_t>> maybe(std::optional<std::set<int16_t>> input) override {
        if (!input) {
            return std::set<int16_t>{INT16_MIN};
        }

        if (input->empty()) {
            return std::nullopt;
        }

        input->insert(INT16_MAX);
        return input;
    }

    std::map<Shade, std::optional<Tag>> tagged(std::map<Shade, std::optional<Tag>> input) override {
        for (auto& [shade, tag] : input) {
            tag = tag ? std::nullopt : std::optional<Tag>(Tag{"filled", static_cast<int32_t>(shade)});
        }

        return input;
    }

    // U+00E9 and U+0065 U+0301 are canonically equivalent but distinct keys, so both must reach Swift.
    std::map<std::string, int32_t> accents() override {
        return {{"\xC3\xA9", 1}, {"e\xCC\x81", 2}};
    }

    Shelf relay(std::shared_ptr<Echo> echo, Shelf input) override {
        auto echoed = echo->shelf(std::move(input));
        echoed.labels.insert(echo->describe(7) + echo->describe(std::string("x")));
        return echoed;
    }

    // Every call checks its sets and maps at the C boundary, which rejects two equal keys before any language sees them.
    bool rejectsDuplicates() override {
        const char letter = 'a';
        const polyglue_bytes_view twice[] = {{reinterpret_cast<const uint8_t*>(&letter), 1}, {reinterpret_cast<const uint8_t*>(&letter), 1}};
        const polyglue_bytes_view distinct[] = {{reinterpret_cast<const uint8_t*>("a"), 1}, {reinterpret_cast<const uint8_t*>("b"), 1}};
        uint64_t total = 0;
        const auto rejected = polyglue_private_check_polyglue_keys_set_string(polyglue_keys_set_string{twice, 2}, &total);
        total = 0;
        const auto accepted = polyglue_private_check_polyglue_keys_set_string(polyglue_keys_set_string{distinct, 2}, &total);
        return rejected == POLYGLUE_INVALID_ARGUMENT && accepted == POLYGLUE_OK;
    }

    std::string find(int32_t id) override {
        return "id" + std::to_string(id);
    }

    int32_t find(std::string name) override {
        return static_cast<int32_t>(name.size());
    }
};

}  // namespace app::keys

#endif
