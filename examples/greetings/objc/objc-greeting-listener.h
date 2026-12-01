#pragma once

#import "polyglue-objc.h"

NS_ASSUME_NONNULL_BEGIN

// The listener keeps the text of the last greeting C++ announced to it.
@interface ObjcGreetingListener : NSObject <PolyGlueGreetingsGreetingListener>
@property(nonatomic, readonly, copy) NSString *text;
@end

NS_ASSUME_NONNULL_END
