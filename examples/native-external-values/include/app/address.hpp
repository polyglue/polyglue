#ifndef APP_ADDRESS_HPP
#define APP_ADDRESS_HPP

#include <string>
#include <utility>
#include <vector>

namespace app {

// The app's own address, which PolyGlue never sees.
class Address {
   public:
    Address(std::string street, std::vector<std::string> labels) : storedStreet(std::move(street)), storedLabels(std::move(labels)) {}

    const std::string& street() const noexcept { return storedStreet; }
    const std::vector<std::string>& labels() const noexcept { return storedLabels; }

    bool operator==(const Address&) const = default;

   private:
    std::string storedStreet;
    std::vector<std::string> storedLabels;
};

}  // namespace app

#endif
