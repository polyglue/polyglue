#ifndef CONFORMANCE_PAIRS_HOSTS_DISTANCE_HPP
#define CONFORMANCE_PAIRS_HOSTS_DISTANCE_HPP

namespace conformance::hosts {

// The distance in meters that C++ already has.
class Distance {
   public:
    explicit Distance(double meters) : storedMeters(meters) {}

    double meters() const { return storedMeters; }

    bool operator==(const Distance&) const = default;

   private:
    double storedMeters;
};

}  // namespace conformance::hosts

#endif
