#import <CoreFoundation/CoreFoundation.h>

#include <polyglue/objc/values.hpp>
#include <polyglue/text.hpp>
#include <string_view>

namespace polyglue::objc {

void Values::require(id value, Class type) {
    if (![value isKindOfClass:type]) {
        Failures::refuse(value == nil ? "A value is nil" : "A value has another class than its type");
    }
}

// Two halves of a character that stand alone have no UTF-8, so such a text is refused.
std::string Values::text(NSString *value) {
    require(value, [NSString class]);
    const auto source = (__bridge CFStringRef)value;
    const auto range = CFRangeMake(0, CFStringGetLength(source));
    CFIndex size = 0;

    if (CFStringGetBytes(source, range, kCFStringEncodingUTF8, 0, false, nullptr, 0, &size) != range.length) {
        Failures::refuse("A text is not valid Unicode");
    }

    std::string result(static_cast<std::size_t>(size), '\0');
    (void)CFStringGetBytes(source, range, kCFStringEncodingUTF8, 0, false, reinterpret_cast<UInt8 *>(result.data()), size, nullptr);
    return result;
}

NSString *Values::text(const std::string &value) {
    detail::Text::require(value);

    // Foundation drops a mark at the start of a text, so another character stands before it.
    if (value.starts_with("\xef\xbb\xbf")) {
        return [text("x" + value) substringFromIndex:1];
    }

    return CFBridgingRelease(CFStringCreateWithBytes(kCFAllocatorDefault, reinterpret_cast<const UInt8 *>(value.data()), static_cast<CFIndex>(value.size()), kCFStringEncodingUTF8, false));
}

std::vector<std::uint8_t> Values::bytes(NSData *value) {
    require(value, [NSData class]);
    const auto *first = static_cast<const std::uint8_t *>(value.bytes);
    return {first, first + value.length};
}

NSData *Values::bytes(const std::vector<std::uint8_t> &value) {
    return [NSData dataWithBytes:value.data() length:value.size()];
}

Uuid Values::uuid(NSUUID *value) {
    require(value, [NSUUID class]);
    Uuid::Bytes bytes{};
    [value getUUIDBytes:bytes.data()];
    return Uuid(bytes);
}

NSUUID *Values::uuid(const Uuid &value) {
    return [[NSUUID alloc] initWithUUIDBytes:value.bytes().data()];
}

bool Values::boolean(NSNumber *value) {
    require(value, [NSNumber class]);

    if (CFGetTypeID((__bridge CFTypeRef)value) != CFBooleanGetTypeID()) {
        Failures::refuse("A number is not a bool");
    }

    return value.boolValue;
}

double Values::real(NSNumber *value) {
    require(value, [NSNumber class]);
    const auto kind = *value.objCType;

    if ((kind != *@encode(float) && kind != *@encode(double)) || [value isKindOfClass:[NSDecimalNumber class]]) {
        Failures::refuse("A number is not a floating-point number");
    }

    return value.doubleValue;
}

bool Values::isUnsigned(NSNumber *value) {
    require(value, [NSNumber class]);
    const auto kind = *value.objCType;

    if (CFGetTypeID((__bridge CFTypeRef)value) == CFBooleanGetTypeID() || kind == *@encode(float) || kind == *@encode(double)) {
        Failures::refuse("A number is not an integer");
    }

    return std::string_view("CSILQ").find(kind) != std::string_view::npos;
}

}  // namespace polyglue::objc
