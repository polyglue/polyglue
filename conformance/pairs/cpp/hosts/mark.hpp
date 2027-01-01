#ifndef CONFORMANCE_PAIRS_HOSTS_MARK_HPP
#define CONFORMANCE_PAIRS_HOSTS_MARK_HPP

#include <string>
#include <utility>

namespace conformance::hosts {

// The mark that C++ already has.
class Mark {
   public:
    Mark(std::string label, double weight) : storedLabel(std::move(label)), storedWeight(weight) {}

    const std::string& label() const { return storedLabel; }

    double weight() const { return storedWeight; }

    bool operator==(const Mark&) const = default;

   private:
    std::string storedLabel;
    double storedWeight;
};

}  // namespace conformance::hosts

#endif
