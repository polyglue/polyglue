#ifndef CONFORMANCE_PAIRS_CPP_CLERK_HPP
#define CONFORMANCE_PAIRS_CPP_CLERK_HPP

#include <cstdint>
#include <pairs/Clerk.hpp>
#include <string>

namespace conformance::pairs {

// The clerk that C++ implements.
class CppClerk final : public Clerk {
   public:
    explicit CppClerk(std::int32_t number) : storedNumber(number) {}

    std::string name() override { return "cpp:" + std::to_string(storedNumber); }

   private:
    std::int32_t storedNumber;
};

}  // namespace conformance::pairs

#endif
