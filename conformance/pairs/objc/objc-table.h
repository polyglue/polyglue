#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

/// The values of one type in their order. The value after a known one is the answer of a partner.
@interface ObjcTable<Value> : NSObject

@property(nonatomic, readonly, copy) NSArray<NSString *> *ids;
@property(nonatomic, readonly, copy) NSArray<Value> *values;

- (instancetype)initWithIds:(NSArray<NSString *> *)ids values:(NSArray<Value> *)values NS_DESIGNATED_INITIALIZER;
- (instancetype)init NS_UNAVAILABLE;

/// Compares by value. Numbers with a fraction compare by their bits, because both zeros are equal otherwise, and every NaN is equal.
+ (BOOL)value:(nullable id)left isSame:(nullable id)right;

/// Finds the first match, because the minimum of an unsigned type is zero.
- (nullable Value)follow:(Value)value error:(NSError *_Nullable *_Nullable)error;

@end

NS_ASSUME_NONNULL_END
