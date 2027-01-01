#pragma once

#import <Foundation/Foundation.h>

#include <chrono>
#include <cstdint>

namespace polyglue::objc {

// The Foundation types of dates and times. A value that cannot exist on the other side fails with ConversionFailed.
class Times {
   public:
    using Timestamp = std::chrono::sys_time<std::chrono::microseconds>;

    Times() = delete;

    static NSDateComponents* date(std::chrono::year_month_day value);
    static NSDateComponents* time(std::chrono::microseconds value);
    static NSDate* timestamp(Timestamp value);
    static NSTimeInterval duration(std::chrono::nanoseconds value);

    static std::chrono::year_month_day date(NSDateComponents* value);
    static std::chrono::microseconds time(NSDateComponents* value);
    static Timestamp timestamp(NSDate* value);
    static std::chrono::nanoseconds duration(NSTimeInterval value);

   private:
    [[noreturn]] static void refuse(const char* message);
    static std::int64_t component(NSInteger value, std::int64_t maximum);
    static std::int64_t count(NSTimeInterval seconds, std::int64_t secondsBefore, std::int64_t unitsPerSecond);
};

}  // namespace polyglue::objc
