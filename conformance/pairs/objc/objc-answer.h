#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

/// The end of an async operation or of one read of a stream, which holds a value, an error or neither.
@interface ObjcAnswer : NSObject

@property(nonatomic, readonly, nullable) id value;
@property(nonatomic, readonly, nullable) NSError *error;

- (instancetype)initWithValue:(nullable id)value error:(nullable NSError *)error NS_DESIGNATED_INITIALIZER;
- (instancetype)init NS_UNAVAILABLE;

/// Starts an operation and blocks the calling thread until it ends. Raises an exception after ten seconds.
+ (instancetype)waitFor:(void (^)(void (^done)(id _Nullable value, NSError *_Nullable error)))start;

@end

NS_ASSUME_NONNULL_END
