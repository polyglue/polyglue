#pragma once

#import <CoreFoundation/CoreFoundation.h>
#import <Foundation/Foundation.h>
#import <objc/runtime.h>

#include <polyglue/array.h>
#include <polyglue/value-capture.h>
#include <polyglue/runtime-error.hpp>

#include <cmath>
#include <limits>
#include <new>
#include <type_traits>
#include <utility>
#include <vector>

namespace polyglue {

class ObjcValues {
   public:
    explicit ObjcValues(pg_status invalid) : invalid_(invalid) {}

    void requireObject(id value, Class type) const {
        if (![value isKindOfClass:type]) {
            throw RuntimeError(invalid_);
        }
    }

    void requireExactObject(id value, Class type) const {
        if (object_getClass(value) != type) {
            throw RuntimeError(invalid_);
        }
    }

    uint8_t captureBoolean(NSNumber *number) const {
        requireObject(number, [NSNumber class]);

        if (CFGetTypeID((__bridge CFTypeRef)number) != CFBooleanGetTypeID()) {
            throw RuntimeError(invalid_);
        }

        return number.boolValue ? 1 : 0;
    }

    template <typename Value>
    Value captureNumber(NSNumber *number) const {
        requireObject(number, [NSNumber class]);

        if (CFGetTypeID((__bridge CFTypeRef)number) == CFBooleanGetTypeID() || [number isKindOfClass:[NSDecimalNumber class]]) {
            throw RuntimeError(invalid_);
        }

        const char kind = number.objCType[0];

        if constexpr (std::is_floating_point_v<Value>) {
            if (kind != 'f' && kind != 'd') {
                throw RuntimeError(invalid_);
            }

            const auto value = number.doubleValue;
            const auto maximum = std::numeric_limits<Value>::max();

            if (std::isfinite(value) && (value > maximum || value < -maximum)) {
                throw RuntimeError(invalid_);
            }

            return static_cast<Value>(value);
        } else {
            switch (kind) {
                case 'c':
                case 's':
                case 'i':
                case 'l':
                case 'q':
                    return narrowInteger<Value>(number.longLongValue);
                case 'C':
                case 'S':
                case 'I':
                case 'L':
                case 'Q':
                    return narrowInteger<Value>(number.unsignedLongLongValue);
                default:
                    throw RuntimeError(invalid_);
            }
        }
    }

    pg_bytes_view capture(NSString *text) {
        if (![text isKindOfClass:[NSString class]]) {
            throw RuntimeError(invalid_);
        }

        __attribute__((objc_precise_lifetime)) NSString *stable = [text copy];
        const auto value = (__bridge CFStringRef)stable;
        const auto range = CFRangeMake(0, CFStringGetLength(value));
        CFIndex length = 0;
        const auto measured = CFStringGetBytes(value, range, kCFStringEncodingUTF8, 0, false, nullptr, 0, &length);

        if (measured != range.length) {
            throw RuntimeError(invalid_);
        }

        reserve(static_cast<uint64_t>(length));
        NSMutableData *data = [[NSMutableData alloc] initWithLength:static_cast<NSUInteger>(length)];

        if (data == nil) {
            throw RuntimeError(PG_RESOURCE_EXHAUSTED);
        }

        if (length != 0) {
            CFIndex used = 0;
            const auto converted = CFStringGetBytes(value, range, kCFStringEncodingUTF8, 0, false, static_cast<UInt8 *>(data.mutableBytes), length, &used);

            if (converted != range.length || used != length) {
                throw RuntimeError(invalid_);
            }
        }

        return keep(data);
    }

    pg_bytes_view capture(NSData *data) {
        if (![data isKindOfClass:[NSData class]]) {
            throw RuntimeError(invalid_);
        }

        reserve(data.length);
        return keep([data copy]);
    }

    pg_array_view keepArray(id value, pg_array_view view, size_t width) {
        reserve(view.count * width);
        keepObject(value);
        return view;
    }

    static NSString *text(pg_bytes_view view) {
        check(view, PG_VALUE_UTF8);

        if (view.size == 0) {
            return @"";
        }

        if (view.size >= 3 && view.data[0] == 0xef && view.data[1] == 0xbb && view.data[2] == 0xbf) {
            // A leading ASCII character keeps Foundation from consuming an initial U+FEFF.
            std::vector<uint8_t> prefixed;
            prefixed.reserve(static_cast<size_t>(view.size) + 1);
            prefixed.push_back('x');
            prefixed.insert(prefixed.end(), view.data, view.data + view.size);
            return [decodeText({prefixed.data(), prefixed.size()}) substringFromIndex:1];
        }

        return decodeText(view);
    }

    static NSData *bytes(pg_bytes_view view) {
        check(view, PG_VALUE_BYTES);
        NSData *data = [[NSData alloc] initWithBytes:view.data length:static_cast<NSUInteger>(view.size)];

        if (data == nil) {
            throw RuntimeError(PG_RESOURCE_EXHAUSTED);
        }

        return data;
    }

    static NSString *text(pg_token owner) {
        return read<NSString, pg_bytes_view, text, pg_value_read>(owner, PG_VALUE_UTF8);
    }

    static NSData *bytes(pg_token owner) {
        return read<NSData, pg_bytes_view, bytes, pg_value_read>(owner, PG_VALUE_BYTES);
    }

    template <typename Object, Object *(*Decode)(pg_array_view)>
    static Object *readArray(pg_token owner, pg_scalar_kind kind) {
        return read<Object, pg_array_view, Decode, pg_array_read>(owner, kind);
    }

   private:
    template <typename Value, typename Source>
    Value narrowInteger(Source value) const {
        if (!std::in_range<Value>(value)) {
            throw RuntimeError(invalid_);
        }

        return static_cast<Value>(value);
    }

    static NSString *decodeText(pg_bytes_view view) {
        const auto text = CFStringCreateWithBytes(kCFAllocatorDefault, view.data, static_cast<CFIndex>(view.size), kCFStringEncodingUTF8, false);

        if (text == nullptr) {
            throw RuntimeError(PG_RESOURCE_EXHAUSTED);
        }

        return CFBridgingRelease(text);
    }

    static void check(pg_bytes_view view, pg_value_kind kind) {
        const auto status = pg_value_validate(kind, view);

        if (status != PG_OK) {
            throw RuntimeError(status == PG_INVALID_ARGUMENT ? PG_INVALID_DESCRIPTOR : status);
        }
    }

    template <typename Object, typename View, Object *(*Decode)(View), auto Read>
    static Object *read(pg_token owner, uint32_t kind) {
        struct Result {
            Object *value = nil;
        };

        Result result;
        const auto reader = [](void *cookie, View view) noexcept -> pg_status {
            try {
                @try {
                    static_cast<Result *>(cookie)->value = Decode(view);
                    return PG_OK;
                } @catch (id) {
                    return PG_RESOURCE_EXHAUSTED;
                }
            } catch (const RuntimeError &error) {
                return error.status();
            } catch (const std::bad_alloc &) {
                return PG_RESOURCE_EXHAUSTED;
            } catch (...) {
                return PG_INTERNAL_ERROR;
            }
        };
        const auto status = Read(owner, kind, reader, &result);

        if (status != PG_OK) {
            throw RuntimeError(status);
        }

        return result.value;
    }

    void reserve(uint64_t length) {
        if (length > PG_DEFAULT_MAX_VALUE_BYTES || length > PG_DEFAULT_MAX_CONVERSION_BYTES - captured_) {
            throw RuntimeError(PG_RESOURCE_EXHAUSTED);
        }

        captured_ += length;
    }

    pg_bytes_view keep(NSData *data) {
        keepObject(data);
        return {static_cast<const uint8_t *>(data.bytes), data.length};
    }

    void keepObject(id data) {
        if (data == nil) {
            throw RuntimeError(PG_RESOURCE_EXHAUSTED);
        }

        if (storage_ == nil) {
            storage_ = [[NSMutableArray alloc] init];

            if (storage_ == nil) {
                throw RuntimeError(PG_RESOURCE_EXHAUSTED);
            }
        }

        [storage_ addObject:data];
    }

    const pg_status invalid_;
    uint64_t captured_ = 0;
    NSMutableArray *storage_ = nil;
};

}  // namespace polyglue
