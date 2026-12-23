#pragma once

#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

namespace polyglue {

// Compares and hashes the values that generated records, variants and results hold. Floats compare by their bits with all NaNs equal at any depth of a collection, where NSNumber treats +0 and -0 as equal.
class ObjcEquality {
   public:
    static BOOL same(id _Nullable left, id _Nullable right);
    static NSUInteger hash(id _Nullable value);

   private:
    static BOOL sameNumbers(NSNumber *left, NSNumber *right);
    static BOOL sameArrays(NSArray *left, NSArray *right);
    static BOOL sameDictionaries(NSDictionary *left, NSDictionary *right);
    static BOOL isFloat(NSNumber *number);
};

}  // namespace polyglue

NS_ASSUME_NONNULL_END
