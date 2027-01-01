#import "objc-device-name.h"

#include <stdatomic.h>

static atomic_long createdDeviceNames = 0;

@implementation ObjcDeviceName {
    NSString *storedName;
}

+ (NSInteger)created {
    return (NSInteger)atomic_load(&createdDeviceNames);
}

- (instancetype)init {
    self = [super init];

    if (self != nil) {
        const long number = atomic_fetch_add(&createdDeviceNames, 1) + 1;
        storedName = [NSString stringWithFormat:@"Objective-C device %ld", number];
    }

    return self;
}

- (nullable NSString *)nameWithError:(NSError **)error {
    return storedName;
}

@end
