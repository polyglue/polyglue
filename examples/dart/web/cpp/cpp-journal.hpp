#ifndef JOURNAL_CPP_JOURNAL_HPP
#define JOURNAL_CPP_JOURNAL_HPP

#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <polyglue-native.hpp>
#include <string>
#include <utility>
#include <vector>

namespace app::journal {

// The journal keeps the entries it receives and tells a listener about a new entry whose 64-bit values sit at the edges of their range.
class CppJournal final : public Journal {
   public:
    explicit CppJournal(std::string owner) : storedOwner(std::move(owner)) {}

    std::string owner() override {
        return storedOwner;
    }

    int32_t add(Entry entry) override {
        storedEntries.push_back(std::move(entry));
        return static_cast<int32_t>(storedEntries.size());
    }

    std::optional<Entry> last() override {
        if (storedEntries.empty()) {
            return std::nullopt;
        }

        return storedEntries.back();
    }

    int32_t tell(std::shared_ptr<Listener> listener, std::string title) override {
        const std::vector<std::uint8_t> data{0, 127, 255};
        listener->heard(Entry{std::move(title), std::numeric_limits<int64_t>::min(), std::numeric_limits<uint64_t>::max(), -0.0, data, std::nullopt, Tone::Loud, Marks::Starred | Marks::Shared});
        return 1;
    }

    int64_t stamp() override {
        return std::numeric_limits<int64_t>::max() - 6;
    }

   private:
    std::string storedOwner;
    std::vector<Entry> storedEntries;
};

}  // namespace app::journal

#endif
