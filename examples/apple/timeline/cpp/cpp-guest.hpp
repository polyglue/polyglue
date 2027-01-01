#ifndef POLYGLUE_EXAMPLE_TIMELINE_CPP_GUEST_HPP
#define POLYGLUE_EXAMPLE_TIMELINE_CPP_GUEST_HPP

#include <string>
#include <timeline/Guest.hpp>
#include <utility>

namespace app::timeline {

// A C++ guest that Swift receives inside variant cases and hands back.
class CppGuest final : public Guest {
   public:
    explicit CppGuest(std::string name) : storedName(std::move(name)) {}

    std::string name() override {
        return storedName;
    }

   private:
    std::string storedName;
};

}  // namespace app::timeline

#endif
