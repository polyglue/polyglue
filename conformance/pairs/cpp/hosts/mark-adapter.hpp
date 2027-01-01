#ifndef CONFORMANCE_PAIRS_HOSTS_MARK_ADAPTER_HPP
#define CONFORMANCE_PAIRS_HOSTS_MARK_ADAPTER_HPP

#include <hosts/mark.hpp>
#include <pairs/MarkValue.hpp>
#include <stdexcept>

namespace conformance::hosts {

// Converts between the mark of C++ and its representation, and rejects a negative weight in both directions.
class MarkAdapter {
   public:
    static pairs::MarkValue toRepresentation(const Mark& value) { return pairs::MarkValue{value.label(), validated(value.weight())}; }

    static Mark fromRepresentation(const pairs::MarkValue& value) { return Mark(value.label, validated(value.weight)); }

   private:
    static double validated(double weight) {
        if (weight < 0.0) {
            throw std::invalid_argument("The weight is negative");
        }

        return weight;
    }
};

}  // namespace conformance::hosts

#endif
