#include <algorithm>
#include <cstdint>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include <labels/Price.hpp>
#include <labels/TextFormat.hpp>
#include <labels/Transform.hpp>

namespace app::labels::example {

// A price that fails one operation on purpose, so the check sees how each kind of Swift operation reports it.
class CppPrice final : public app::labels::Price {
   public:
    explicit CppPrice(int64_t cents) : storedCents(cents) {}

    std::string label() override {
        return std::to_string(storedCents / 100) + " EUR";
    }

    int64_t split(int32_t parts) override {
        if (parts <= 0) {
            throw std::invalid_argument("A price needs at least one part");
        }

        return storedCents / parts;
    }

   private:
    int64_t storedCents;
};

}  // namespace app::labels::example

std::shared_ptr<app::labels::Price> app::labels::Price::create(int64_t cents) {
    return std::make_shared<app::labels::example::CppPrice>(cents);
}

std::string app::labels::TextFormat::upper(std::string text) {
    if (text.empty()) {
        throw std::invalid_argument("A label needs a text");
    }

    std::ranges::transform(text, text.begin(), [](char letter) { return letter >= 'a' && letter <= 'z' ? static_cast<char>(letter - 'a' + 'A') : letter; });
    return text;
}

std::string app::labels::TextFormat::join(std::vector<std::string> words, std::string separator) {
    std::string joined;

    for (const auto& word : words) {
        joined += joined.empty() ? word : separator + word;
    }

    return joined;
}

std::vector<std::string> app::labels::TextFormat::convert(std::vector<std::string> words, app::labels::Transform change) {
    for (auto& word : words) {
        word = change(std::move(word));
    }

    return words;
}

void app::labels::TextFormat::clear(std::span<uint8_t> target) {
    std::ranges::fill(target, uint8_t{0});
}

void app::labels::TextFormat::reset() {}

void app::labels::TextFormat::load(std::string name, polyglue::Completion<std::string> completion) {
    completion.complete(std::move(name));
}
