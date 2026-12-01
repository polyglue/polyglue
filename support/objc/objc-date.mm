#import <polyglue/objc-date.h>

#include <polyglue/time.h>

@implementation PolyGlueDate {
    int64_t storedDays;
    NSInteger storedYear;
    NSInteger storedMonth;
    NSInteger storedDay;
}

// The conversions follow the civil calendar algorithms of Howard Hinnant, with floor division so that dates before 1970 stay exact.
+ (int64_t)daysFromYear:(int64_t)year month:(int64_t)month day:(int64_t)day {
    const int64_t shiftedYear = month <= 2 ? year - 1 : year;
    const int64_t era = (shiftedYear >= 0 ? shiftedYear : shiftedYear - 399) / 400;
    const int64_t yearOfEra = shiftedYear - era * 400;
    const int64_t dayOfYear = (153 * (month > 2 ? month - 3 : month + 9) + 2) / 5 + day - 1;
    const int64_t dayOfEra = yearOfEra * 365 + yearOfEra / 4 - yearOfEra / 100 + dayOfYear;
    return era * 146097 + dayOfEra - 719468;
}

+ (nullable instancetype)dateWithYear:(NSInteger)year month:(NSInteger)month day:(NSInteger)day {
    if (year < 1 || year > 9999 || month < 1 || month > 12 || day < 1) {
        return nil;
    }

    const int64_t days = [self daysFromYear:year month:month day:day];
    PolyGlueDate *date = [self dateWithDaysSinceEpoch:days];

    if (date == nil || date->storedMonth != month || date->storedDay != day) {
        return nil;
    }

    return date;
}

+ (nullable instancetype)dateWithDaysSinceEpoch:(int64_t)days {
    if (!polyglue_private_valid_polyglue_date(days)) {
        return nil;
    }

    const int64_t shifted = days + 719468;
    const int64_t era = (shifted >= 0 ? shifted : shifted - 146096) / 146097;
    const int64_t dayOfEra = shifted - era * 146097;
    const int64_t yearOfEra = (dayOfEra - dayOfEra / 1460 + dayOfEra / 36524 - dayOfEra / 146096) / 365;
    const int64_t dayOfYear = dayOfEra - (365 * yearOfEra + yearOfEra / 4 - yearOfEra / 100);
    const int64_t monthIndex = (5 * dayOfYear + 2) / 153;
    const int64_t month = monthIndex < 10 ? monthIndex + 3 : monthIndex - 9;

    PolyGlueDate *date = [super new];
    date->storedDays = days;
    date->storedYear = static_cast<NSInteger>(yearOfEra + era * 400 + (month <= 2 ? 1 : 0));
    date->storedMonth = static_cast<NSInteger>(month);
    date->storedDay = static_cast<NSInteger>(dayOfYear - (153 * monthIndex + 2) / 5 + 1);
    return date;
}

+ (nullable instancetype)dateWithDateComponents:(NSDateComponents *)components {
    if (components.year == NSDateComponentUndefined || components.month == NSDateComponentUndefined || components.day == NSDateComponentUndefined) {
        return nil;
    }

    return [self dateWithYear:components.year month:components.month day:components.day];
}

- (int64_t)daysSinceEpoch {
    return storedDays;
}

- (NSInteger)year {
    return storedYear;
}

- (NSInteger)month {
    return storedMonth;
}

- (NSInteger)day {
    return storedDay;
}

- (NSDateComponents *)dateComponents {
    NSDateComponents *components = [[NSDateComponents alloc] init];
    components.calendar = [NSCalendar calendarWithIdentifier:NSCalendarIdentifierGregorian];
    components.year = storedYear;
    components.month = storedMonth;
    components.day = storedDay;
    return components;
}

- (id)copyWithZone:(nullable NSZone *)zone {
    (void)zone;
    return self;
}

- (BOOL)isEqual:(id)object {
    return self == object || ([object isKindOfClass:[PolyGlueDate class]] && ((PolyGlueDate *)object)->storedDays == storedDays);
}

- (NSUInteger)hash {
    return static_cast<NSUInteger>(storedDays);
}

- (NSString *)description {
    return [NSString stringWithFormat:@"%04ld-%02ld-%02ld", static_cast<long>(storedYear), static_cast<long>(storedMonth), static_cast<long>(storedDay)];
}

@end
