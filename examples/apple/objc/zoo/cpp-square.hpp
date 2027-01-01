#ifndef OBJC_ZOO_CPP_SQUARE_HPP
#define OBJC_ZOO_CPP_SQUARE_HPP

#include <zoo/Square.hpp>

namespace fixture {

// A C++ square that Objective-C calls through its call-only class hierarchy.
class CppSquare final : public zoo::Square {
   public:
    explicit CppSquare(double side) : storedSide(side) {}

    double area() override {
        return storedSide * storedSide;
    }

    double side() override {
        return storedSide;
    }

   private:
    double storedSide;
};

}  // namespace fixture

#endif
