#ifndef ATELIER_CPP_STORE_HPP
#define ATELIER_CPP_STORE_HPP

#include <atelier/Store.hpp>
#include <cstdint>
#include <map>
#include <optional>
#include <string>

namespace atelier {

// A C++ store that Studio.store() creates. The Python check sets it in the shared service slot and reaches it through ServiceRegistry.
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
