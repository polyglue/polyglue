#pragma once

#include <polyglue/objc-values-private.h>
#include <polyglue/float-word.hpp>

namespace polyglue {

class ObjcScalarLists {
   public:
    template <typename Element, bool Boolean>
    static NSArray<NSNumber *> *decode(polyglue_array_view view, polyglue_scalar_kind kind) {
        const auto status = polyglue_array_validate(kind, view);

        if (status != POLYGLUE_OK) {
            throw RuntimeError(::polyglue::StatusCode::from(status == POLYGLUE_INVALID_ARGUMENT ? POLYGLUE_INVALID_DESCRIPTOR : status));
        }

        return boxList<Element, Boolean>(view);
    }

    template <typename Element, bool Boolean>
    static NSArray<NSNumber *> *read(polyglue_token owner, polyglue_scalar_kind kind) {
        return ObjcValues::readArray<NSArray<NSNumber *>, boxList<Element, Boolean>>(owner, kind);
    }

    template <typename Element, bool Boolean>
    static NSArray<NSNumber *> *snapshot(NSArray<NSNumber *> *values) {
        return ObjcValues::snapshotCollection([&] {
            ObjcValues capture(POLYGLUE_INVALID_ARGUMENT);
            return boxList<Element, Boolean>(capture.captureScalarList<Element, Boolean>(values));
        });
    }

    // An enum or flags list keeps only declared values, so an unknown element from native code is an invalid descriptor.
    template <typename Element, int (*Valid)(Element)>
    static NSArray<NSNumber *> *decodeNominal(polyglue_array_view view, polyglue_scalar_kind kind) {
        const auto status = polyglue_array_validate(kind, view);

        if (status != POLYGLUE_OK) {
            throw RuntimeError(::polyglue::StatusCode::from(status == POLYGLUE_INVALID_ARGUMENT ? POLYGLUE_INVALID_DESCRIPTOR : status));
        }

        return boxNominal<Element, Valid>(view);
    }

    template <typename Element, int (*Valid)(Element)>
    static NSArray<NSNumber *> *readNominal(polyglue_token owner, polyglue_scalar_kind kind) {
        return ObjcValues::readArray<NSArray<NSNumber *>, boxNominal<Element, Valid>>(owner, kind);
    }

    template <typename Element>
    static bool equalFloats(NSArray<NSNumber *> *left, NSArray<NSNumber *> *right) {
        if (left == right) {
            return true;
        }

        if (left == nil || right == nil || left.count != right.count) {
            return false;
        }

        for (NSUInteger index = 0; index < left.count; ++index) {
            if (floatBits<Element>(left[index]) != floatBits<Element>(right[index])) {
                return false;
            }
        }

        return true;
    }

    template <typename Element>
    static NSUInteger hashFloats(NSArray<NSNumber *> *values) {
        NSUInteger hash = 0;

        for (NSNumber *number in values) {
            hash = hash * 31 + static_cast<NSUInteger>(floatBits<Element>(number));
        }

        return hash;
    }

   private:
    template <typename Element, bool Boolean>
    static NSArray<NSNumber *> *boxList(polyglue_array_view view) {
        constexpr auto bytesPerElement = sizeof(Element) + 2 * sizeof(NSNumber *);

        if (view.count > POLYGLUE_DEFAULT_MAX_CONVERSION_BYTES / bytesPerElement) {
            throw RuntimeError(Status::ResourceExhausted);
        }

        const auto *values = static_cast<const Element *>(view.data);
        NSMutableArray<NSNumber *> *items = [[NSMutableArray alloc] initWithCapacity:view.count];

        if (items == nil) {
            throw RuntimeError(Status::ResourceExhausted);
        }

        for (uint64_t index = 0; index < view.count; ++index) {
            NSNumber *item = nil;

            if constexpr (Boolean) {
                item = @(values[index] != 0);
            } else {
                item = @(values[index]);
            }

            if (item == nil) {
                throw RuntimeError(Status::ResourceExhausted);
            }

            [items addObject:item];
        }

        NSArray<NSNumber *> *result = [items copy];

        if (result == nil) {
            throw RuntimeError(Status::ResourceExhausted);
        }

        return result;
    }

    template <typename Element, int (*Valid)(Element)>
    static NSArray<NSNumber *> *boxNominal(polyglue_array_view view) {
        const auto *values = static_cast<const Element *>(view.data);

        for (uint64_t index = 0; index < view.count; ++index) {
            if (!Valid(values[index])) {
                throw RuntimeError(Status::InvalidDescriptor);
            }
        }

        return boxList<Element, false>(view);
    }

    template <typename Element>
    static auto floatBits(NSNumber *number) noexcept {
        return FloatWord::comparable(static_cast<Element>(number.doubleValue));
    }
};

}  // namespace polyglue
