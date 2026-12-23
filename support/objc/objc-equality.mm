#import <polyglue/objc-equality-private.h>

#include <polyglue/float-word.hpp>

namespace polyglue {

BOOL ObjcEquality::same(id left, id right) {
    if (left == nil || right == nil) {
        return left == right;
    }

    if ([left isKindOfClass:[NSNumber class]] && [right isKindOfClass:[NSNumber class]]) {
        return sameNumbers(left, right);
    }

    if ([left isKindOfClass:[NSArray class]] && [right isKindOfClass:[NSArray class]]) {
        return sameArrays(left, right);
    }

    if ([left isKindOfClass:[NSDictionary class]] && [right isKindOfClass:[NSDictionary class]]) {
        return sameDictionaries(left, right);
    }

    return [left isEqual:right];
}

// Equal values have equal hashes. A collection hashes its count, as Foundation does, because an element may be a float.
NSUInteger ObjcEquality::hash(id value) {
    if ([value isKindOfClass:[NSNumber class]]) {
        return static_cast<NSUInteger>(FloatWord::comparable([value doubleValue]));
    }

    if ([value isKindOfClass:[NSArray class]] || [value isKindOfClass:[NSDictionary class]]) {
        return [value count];
    }

    return [value hash];
}

BOOL ObjcEquality::sameNumbers(NSNumber *left, NSNumber *right) {
    if (!isFloat(left) && !isFloat(right)) {
        return [left isEqualToNumber:right];
    }

    return FloatWord::comparable(left.doubleValue) == FloatWord::comparable(right.doubleValue);
}

BOOL ObjcEquality::sameArrays(NSArray *left, NSArray *right) {
    if (left.count != right.count) {
        return NO;
    }

    for (NSUInteger index = 0; index < left.count; ++index) {
        if (!same(left[index], right[index])) {
            return NO;
        }
    }

    return YES;
}

BOOL ObjcEquality::sameDictionaries(NSDictionary *left, NSDictionary *right) {
    if (left.count != right.count) {
        return NO;
    }

    for (id key in left) {
        if (!same(left[key], right[key])) {
            return NO;
        }
    }

    return YES;
}

BOOL ObjcEquality::isFloat(NSNumber *number) {
    return *number.objCType == *@encode(float) || *number.objCType == *@encode(double);
}

}  // namespace polyglue
