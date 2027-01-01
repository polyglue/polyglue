#import "objc-camera.h"

#import "optics-frame.h"

@implementation ObjcCamera {
    NSInteger storedCaptured;
}

- (NSInteger)captured {
    return storedCaptured;
}

- (nullable OpticsFrame *)capture:(OpticsFrame *)frame error:(NSError **)error API_AVAILABLE(ios(99.0), macos(99.0)) {
    (void)error;
    storedCaptured += 1;
    return frame;
}

- (BOOL)sizeWithResult:(int32_t *)result error:(NSError **)error {
    (void)error;
    *result = 3;
    return YES;
}

@end
