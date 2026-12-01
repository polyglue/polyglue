#ifndef ATELIER_CPP_STORE_HPP
#define ATELIER_CPP_STORE_HPP

#include <cstdint>
#include <map>
#include <optional>
#include <polyglue-native.hpp>
#include <string>

namespace atelier {

// A C++ store that the install factory puts in the shared service slot, so Python reaches it through ServiceRegistry.
class CppStore final : public Store {
   public:
    void put(std::string key, int64_t amount) override {
        storedAmounts[key] += amount;
    }

    std::optional<int64_t> find(std::string key) override {
        const auto found = storedAmounts.find(key);

        if (found == storedAmounts.end()) {
            return std::nullopt;
        }

        return found->second;
    }

   private:
    std::map<std::string, int64_t> storedAmounts;
};

}  // namespace atelier

#endif
