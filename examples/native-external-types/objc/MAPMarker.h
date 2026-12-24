#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

// The marker of a map the app already uses, which PolyGlue never generates. A tap runs the action of its owner, which returns how often the marker was tapped.
@interface MAPMarker : NSObject

@property(nonatomic, readonly, copy) NSString *title;

- (instancetype)initWithTitle:(NSString *)title onTap:(int32_t (^)(void))onTap NS_DESIGNATED_INITIALIZER;
- (instancetype)init NS_UNAVAILABLE;
- (int32_t)tap;

@end

NS_ASSUME_NONNULL_END
