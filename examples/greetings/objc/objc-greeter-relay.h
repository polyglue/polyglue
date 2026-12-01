#pragma once

#import "polyglue-objc.h"

NS_ASSUME_NONNULL_BEGIN

// The relay greets with the C++ greeter it receives and hands the same greeter back.
@interface ObjcGreeterRelay : NSObject <PolyGlueGreetingsGreeterRelay>
@end

NS_ASSUME_NONNULL_END
