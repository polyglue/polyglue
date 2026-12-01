#pragma once

#import <CoreFoundation/CoreFoundation.h>
#import <Foundation/Foundation.h>
#import <objc/runtime.h>

#import <polyglue/objc-provider-private.h>

#include <polyglue/array.h>
#include <polyglue/list.h>
#include <polyglue/uuid.h>
#include <polyglue/value-capture.h>
#include <polyglue/runtime-error.hpp>

#include <cmath>
#include <cstdlib>
#include <limits>
#include <memory>
#include <new>
#include <type_traits>
#include <utility>
#include <vector>

namespace polyglue {

class ObjcValues {
   public:
    explicit ObjcValues(polyglue_status invalid) : storedInvalid(invalid) {}

    void requireObject(id value, Class type) const {
        if (![value isKindOfClass:type]) {
            throw RuntimeError(::polyglue::StatusCode::from(storedInvalid));
        }
    }

    void requireExactObject(id value, Class type) const {
        if (object_getClass(value) != type) {
            throw RuntimeError(::polyglue::StatusCode::from(storedInvalid));
        }
    }

    uint8_t captureBoolean(NSNumber *number) const {
        requireObject(number, [NSNumber class]);

        if (CFGetTypeID((__bridge CFTypeRef)number) != CFBooleanGetTypeID()) {
            throw RuntimeError(::polyglue::StatusCode::from(storedInvalid));
        }

        return number.boolValue ? 1 : 0;
    }

    template <typename Value>
    Value captureNumber(NSNumber *number) const {
        requireObject(number, [NSNumber class]);

        if (CFGetTypeID((__bridge CFTypeRef)number) == CFBooleanGetTypeID() || [number isKindOfClass:[NSDecimalNumber class]]) {
            throw RuntimeError(::polyglue::StatusCode::from(storedInvalid));
        }

        const char kind = number.objCType[0];

        if constexpr (std::is_floating_point_v<Value>) {
            if (kind != 'f' && kind != 'd') {
                throw RuntimeError(::polyglue::StatusCode::from(storedInvalid));
            }

            const auto value = number.doubleValue;
            const auto maximum = std::numeric_limits<Value>::max();

            if (std::isfinite(value) && (value > maximum || value < -maximum)) {
                throw RuntimeError(::polyglue::StatusCode::from(storedInvalid));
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
                    throw RuntimeError(::polyglue::StatusCode::from(storedInvalid));
            }
        }
    }

    // Keeps a lent provider alive for the call and returns its owner, for a reference nested in a record or optional.
    polyglue_token lend(PolyGlueObjcProvider *provider) {
        if (provider == nil) {
            throw RuntimeError(::polyglue::StatusCode::from(storedInvalid));
        }

        keepObject(provider);
        polyglue_token owner{};
        const auto status = [provider readOwner:&owner];

        if (status != POLYGLUE_OK) {
            throw RuntimeError(::polyglue::StatusCode::from(status));
        }

        return owner;
    }

    polyglue_bytes_view capture(NSString *text, uint64_t limit = POLYGLUE_DEFAULT_MAX_VALUE_BYTES) {
        if (![text isKindOfClass:[NSString class]]) {
            throw RuntimeError(::polyglue::StatusCode::from(storedInvalid));
        }

        __attribute__((objc_precise_lifetime)) NSString *stable = [text copy];
        const auto value = (__bridge CFStringRef)stable;
        const auto range = CFRangeMake(0, CFStringGetLength(value));
        CFIndex length = 0;
        const auto measured = CFStringGetBytes(value, range, kCFStringEncodingUTF8, 0, false, nullptr, 0, &length);

        if (measured != range.length) {
            throw RuntimeError(::polyglue::StatusCode::from(storedInvalid));
        }

        if (static_cast<uint64_t>(length) > limit) {
            throw RuntimeError(Status::ResourceExhausted);
        }

        reserve(static_cast<uint64_t>(length));
        NSMutableData *data = [[NSMutableData alloc] initWithLength:static_cast<NSUInteger>(length)];

        if (data == nil) {
            throw RuntimeError(Status::ResourceExhausted);
        }

        if (length != 0) {
            CFIndex used = 0;
            const auto converted = CFStringGetBytes(value, range, kCFStringEncodingUTF8, 0, false, static_cast<UInt8 *>(data.mutableBytes), length, &used);

            if (converted != range.length || used != length) {
                throw RuntimeError(::polyglue::StatusCode::from(storedInvalid));
            }
        }

        return keep(data);
    }

    polyglue_bytes_view capture(NSData *data, uint64_t limit = POLYGLUE_DEFAULT_MAX_VALUE_BYTES) {
        if (![data isKindOfClass:[NSData class]]) {
            throw RuntimeError(::polyglue::StatusCode::from(storedInvalid));
        }

        const auto length = data.length;

        if (length > limit) {
            throw RuntimeError(Status::ResourceExhausted);
        }

        reserve(length);
        return keep([data copy]);
    }

    template <typename Element>
    polyglue_list_view captureList(NSArray *values) {
        requireObject(values, [NSArray class]);
        const auto count = values.count;
        uint64_t remaining = 0;
        const auto status = polyglue_list_payload_limit(count, &remaining);

        if (status != POLYGLUE_OK) {
            throw RuntimeError(::polyglue::StatusCode::from(status));
        }

        reserve(count * sizeof(polyglue_bytes_view));
        std::vector<polyglue_bytes_view> items;
        items.reserve(count);

        for (id element in values) {
            if (items.size() == count) {
                throw RuntimeError(::polyglue::StatusCode::from(storedInvalid));
            }

            Element *value = element;
            const auto item = capture(value, remaining);

            if (item.size > remaining) {
                throw RuntimeError(Status::ResourceExhausted);
            }

            remaining -= item.size;
            items.push_back(item);
        }

        if (items.size() != count) {
            throw RuntimeError(::polyglue::StatusCode::from(storedInvalid));
        }

        lists.push_back(std::move(items));
        return {lists.back().data(), count};
    }

    polyglue_array_view keepArray(id value, polyglue_array_view view, size_t width) {
        reserve(view.count * width);
        keepObject(value);
        return view;
    }

    template <typename Element, bool Boolean>
    polyglue_array_view captureScalarList(NSArray<NSNumber *> *values) {
        requireObject(values, [NSArray class]);
        const auto count = values.count;
        auto *items = allocateScalars<Element>(count);
        uint64_t index = 0;

        for (NSNumber *number in values) {
            if (index == count) {
                throw RuntimeError(::polyglue::StatusCode::from(storedInvalid));
            }

            if constexpr (Boolean) {
                items[index++] = captureBoolean(number);
            } else {
                items[index++] = captureNumber<Element>(number);
            }
        }

        if (index != count) {
            throw RuntimeError(::polyglue::StatusCode::from(storedInvalid));
        }

        return {items, count};
    }

    // Every element of an enum or flags list must be a declared value.
    template <typename Element>
    void requireValues(polyglue_array_view view, int (*valid)(Element)) const {
        const auto *values = static_cast<const Element *>(view.data);

        for (uint64_t index = 0; index < view.count; ++index) {
            if (!valid(values[index])) {
                throw RuntimeError(::polyglue::StatusCode::from(storedInvalid));
            }
        }
    }

    // A boxed enum or flags value, such as a set element or a dictionary key, must be a declared value.
    template <typename Element>
    Element captureNominal(NSNumber *number, int (*valid)(Element)) const {
        const auto value = captureNumber<Element>(number);

        if (!valid(value)) {
            throw RuntimeError(::polyglue::StatusCode::from(storedInvalid));
        }

        return value;
    }

    // Reserves the element array of a list of records, optionals, lists or references for the duration of the call.
    template <typename Element>
    Element *allocateItems(uint64_t count) {
        return allocateScalars<Element>(count);
    }

    polyglue_status invalid() const {
        return storedInvalid;
    }

    // NSUUID stores the same 16 network-order bytes as the C ABI, so a uuid copies byte for byte.
    static NSUUID *uuid(polyglue_uuid value) {
        return [[NSUUID alloc] initWithUUIDBytes:value.bytes];
    }

    static polyglue_uuid uuid(NSUUID *value) {
        polyglue_uuid result{};
        [value getUUIDBytes:result.bytes];
        return result;
    }

    static NSString *text(polyglue_bytes_view view) {
        check(view, POLYGLUE_VALUE_UTF8);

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

    static NSData *bytes(polyglue_bytes_view view) {
        check(view, POLYGLUE_VALUE_BYTES);
        NSData *data = [[NSData alloc] initWithBytes:view.data length:static_cast<NSUInteger>(view.size)];

        if (data == nil) {
            throw RuntimeError(Status::ResourceExhausted);
        }

        return data;
    }

    static NSString *text(polyglue_token owner) {
        return read<NSString, polyglue_bytes_view, text, polyglue_value_read>(owner, POLYGLUE_VALUE_UTF8);
    }

    static NSData *bytes(polyglue_token owner) {
        return read<NSData, polyglue_bytes_view, bytes, polyglue_value_read>(owner, POLYGLUE_VALUE_BYTES);
    }

    template <typename Element, Element *(*Decode)(polyglue_bytes_view)>
    static NSArray *decodeList(polyglue_list_view value, polyglue_list_kind kind) {
        const auto status = polyglue_list_validate(kind, value);

        if (status != POLYGLUE_OK) {
            throw RuntimeError(::polyglue::StatusCode::from(status == POLYGLUE_INVALID_ARGUMENT ? POLYGLUE_INVALID_DESCRIPTOR : status));
        }

        return materializeList(value.count, [&](uint64_t index) { return Decode(value.elements[index]); });
    }

    template <typename Element, Element *(*Decode)(polyglue_bytes_view)>
    static NSArray *readList(polyglue_token owner, polyglue_list_kind kind) {
        return read<NSArray, const polyglue_list_access *, decodeListAccess<Element, Decode>, polyglue_list_read>(owner, kind);
    }

    template <typename Element, Element *(*Decode)(polyglue_bytes_view)>
    static NSArray *snapshotList(NSArray *value, polyglue_list_kind kind) {
        return snapshotCollection([&] {
            ObjcValues capture(POLYGLUE_INVALID_ARGUMENT);
            return decodeList<Element, Decode>(capture.captureList<Element>(value), kind);
        });
    }

    template <typename Snapshot>
    static NSArray *snapshotCollection(Snapshot snapshot) {
        try {
            return snapshot();
        } catch (const RuntimeError &error) {
            NSExceptionName name = error.status() == polyglue::Status::ResourceExhausted ? NSMallocException : NSInvalidArgumentException;
            [NSException raise:name format:@"Invalid list value (status %u)", polyglue::StatusCode::code(error.status())];
        } catch (const std::bad_alloc &) {
            [NSException raise:NSMallocException format:@"Could not copy the list"];
        }

        __builtin_unreachable();
    }

    template <typename Object, Object *(*Decode)(polyglue_array_view)>
    static Object *readArray(polyglue_token owner, polyglue_scalar_kind kind) {
        return read<Object, polyglue_array_view, Decode, polyglue_array_read>(owner, kind);
    }

   private:
    template <typename Element>
    Element *allocateScalars(uint64_t count) {
        if (count > POLYGLUE_DEFAULT_MAX_VALUE_BYTES / sizeof(Element)) {
            throw RuntimeError(Status::ResourceExhausted);
        }

        const auto size = count * sizeof(Element);
        reserve(size);

        if (size == 0) {
            return nullptr;
        }

        std::unique_ptr<void, decltype(&std::free)> storage(std::malloc(size), std::free);

        if (!storage) {
            throw RuntimeError(Status::ResourceExhausted);
        }

        const auto buffer = static_cast<Element *>(storage.get());
        scalars.push_back(std::move(storage));
        return buffer;
    }

    template <typename Decode>
    static NSArray *materializeList(uint64_t count, Decode decode) {
        NSMutableArray *items = [[NSMutableArray alloc] initWithCapacity:count];

        if (items == nil) {
            throw RuntimeError(Status::ResourceExhausted);
        }

        for (uint64_t index = 0; index < count; ++index) {
            [items addObject:decode(index)];
        }

        NSArray *result = [items copy];

        if (result == nil) {
            throw RuntimeError(Status::ResourceExhausted);
        }

        return result;
    }

    template <typename Element, Element *(*Decode)(polyglue_bytes_view)>
    static NSArray *decodeListAccess(const polyglue_list_access *access) {
        return materializeList(polyglue_list_count(access), [&](uint64_t index) {
            polyglue_bytes_view value{};
            const auto status = polyglue_list_get(access, index, &value);

            if (status != POLYGLUE_OK) {
                throw RuntimeError(::polyglue::StatusCode::from(status));
            }

            return Decode(value);
        });
    }

    template <typename Value, typename Source>
    Value narrowInteger(Source value) const {
        if (!std::in_range<Value>(value)) {
            throw RuntimeError(::polyglue::StatusCode::from(storedInvalid));
        }

        return static_cast<Value>(value);
    }

    static NSString *decodeText(polyglue_bytes_view view) {
        const auto text = CFStringCreateWithBytes(kCFAllocatorDefault, view.data, static_cast<CFIndex>(view.size), kCFStringEncodingUTF8, false);

        if (text == nullptr) {
            throw RuntimeError(Status::ResourceExhausted);
        }

        return CFBridgingRelease(text);
    }

    static void check(polyglue_bytes_view view, polyglue_value_kind kind) {
        const auto status = polyglue_value_validate(kind, view);

        if (status != POLYGLUE_OK) {
            throw RuntimeError(::polyglue::StatusCode::from(status == POLYGLUE_INVALID_ARGUMENT ? POLYGLUE_INVALID_DESCRIPTOR : status));
        }
    }

    template <typename Object, typename View, Object *(*Decode)(View), auto Read>
    static Object *read(polyglue_token owner, uint32_t kind) {
        struct Result {
            Object *value = nil;
        };

        Result result;
        const auto reader = [](void *cookie, View view) noexcept -> polyglue_status {
            try {
                @try {
                    static_cast<Result *>(cookie)->value = Decode(view);
                    return POLYGLUE_OK;
                } @catch (id) {
                    return POLYGLUE_RESOURCE_EXHAUSTED;
                }
            } catch (const RuntimeError &error) {
                return polyglue::StatusCode::code(error.status());
            } catch (const std::bad_alloc &) {
                return POLYGLUE_RESOURCE_EXHAUSTED;
            } catch (...) {
                return POLYGLUE_INTERNAL_ERROR;
            }
        };
        const auto status = Read(owner, kind, reader, &result);

        if (status != POLYGLUE_OK) {
            throw RuntimeError(::polyglue::StatusCode::from(status));
        }

        return result.value;
    }

    void reserve(uint64_t length) {
        if (length > POLYGLUE_DEFAULT_MAX_VALUE_BYTES || length > POLYGLUE_DEFAULT_MAX_CONVERSION_BYTES - captured) {
            throw RuntimeError(Status::ResourceExhausted);
        }

        captured += length;
    }

    polyglue_bytes_view keep(NSData *data) {
        keepObject(data);
        return {static_cast<const uint8_t *>(data.bytes), data.length};
    }

    void keepObject(id data) {
        if (data == nil) {
            throw RuntimeError(Status::ResourceExhausted);
        }

        if (storedStorage == nil) {
            storedStorage = [[NSMutableArray alloc] init];

            if (storedStorage == nil) {
                throw RuntimeError(Status::ResourceExhausted);
            }
        }

        [storedStorage addObject:data];
    }

    const polyglue_status storedInvalid;
    uint64_t captured = 0;
    NSMutableArray *storedStorage = nil;
    std::vector<std::vector<polyglue_bytes_view>> lists;
    std::vector<std::unique_ptr<void, decltype(&std::free)>> scalars;
};

}  // namespace polyglue
