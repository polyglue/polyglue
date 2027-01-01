#import "pairs-order.h"
#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

/// The orders that Objective-C sends.
@interface ObjcOrders : NSObject

/// Holds empty collections and the declared defaults.
+ (PairsOrder *)plain;

/// Holds 5000 counts and names.
+ (PairsOrder *)full;

/// Holds repeated names, a paid card and other values than the defaults.
+ (PairsOrder *)repeated;

@end

NS_ASSUME_NONNULL_END
