#pragma once

#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

/// Marks the generated protocol of an interface that inherits another, so a base module finds the most derived protocol an object implements, even one that a module importing it declares.
@protocol PolyGlueObjcInherited <NSObject>
@end

NS_ASSUME_NONNULL_END
