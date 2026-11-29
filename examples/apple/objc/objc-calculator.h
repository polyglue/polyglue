#pragma once

#include <pthread.h>
#import "polyglue-objc.h"

NS_ASSUME_NONNULL_BEGIN

@interface ObjcCalculator : NSObject <CalcCalculator>
- (instancetype)initWithRegistrationThread:(pthread_t)thread;
@end

NS_ASSUME_NONNULL_END
