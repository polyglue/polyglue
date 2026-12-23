#import <Foundation/Foundation.h>
#import "pairs-objc.h"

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
