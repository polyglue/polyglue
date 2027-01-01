#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

/// The mark that the Objective-C app already has.
@interface HostMark : NSObject

@property(nonatomic, readonly, copy) NSString *label;
@property(nonatomic, readonly) double weight;

- (instancetype)initWithLabel:(NSString *)label weight:(double)weight NS_DESIGNATED_INITIALIZER;
- (instancetype)init NS_UNAVAILABLE;

@end

NS_ASSUME_NONNULL_END
