#pragma once

#import <Foundation/Foundation.h>

#include <chrono>
#include <cstdint>
#include <limits>
#include <polyglue/objc/failures.hpp>
#include <polyglue/uuid.hpp>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace polyglue::objc {

// Reads and makes the Foundation objects that stand for one value.
class Values {
   public:
    Values() = delete;

    // A collection of Objective-C can hold any object, so its class is checked.
    static void require(id value, Class type);

    static std::string text(NSString* value);
    static NSString* text(const std::string& value);

    static std::vector<std::uint8_t> bytes(NSData* value);
    static NSData* bytes(const std::vector<std::uint8_t>& value);

    static Uuid uuid(NSUUID* value);
    static NSUUID* uuid(const Uuid& value);

    template <typename T>
    static T number(NSNumber* value) {
        if constexpr (std::is_same_v<T, bool>) {
            return boolean(value);
        } else if constexpr (std::is_floating_point_v<T>) {
            const auto number = real(value);

            if (number <= std::numeric_limits<double>::max() && number >= std::numeric_limits<double>::lowest() && (number > std::numeric_limits<T>::max() || number < std::numeric_limits<T>::lowest())) {
                Failures::refuse("A number is outside the range of its type");
            }

            return static_cast<T>(number);
        } else {
            return isUnsigned(value) ? narrow<T>(value.unsignedLongLongValue) : narrow<T>(value.longLongValue);
        }
    }

   private:
    static bool boolean(NSNumber* value);
    static double real(NSNumber* value);

    // Refuses a number that is not an integer.
    static bool isUnsigned(NSNumber* value);

    template <typename T, typename Source>
    static T narrow(Source value) {
        if (!std::in_range<T>(value)) {
            Failures::refuse("A number is outside the range of its type");
        }

        return static_cast<T>(value);
    }
};

}  // namespace polyglue::objc
