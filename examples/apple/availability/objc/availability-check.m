#import <Foundation/Foundation.h>
#import "optics-probe.h"

#import "objc-camera.h"

// C++ calls the Objective-C camera: the method every system has runs, and the one that needs a newer system fails before Objective-C runs.
int main(void) {
    @autoreleasepool {
        ObjcCamera *camera = [[ObjcCamera alloc] init];
        NSError *error = nil;
        int32_t checked = 0;

        if (![OpticsProbe check:camera result:&checked error:&error] || checked != 1) {
            return EXIT_FAILURE;
        }

        if (camera.captured != 0) {
            return EXIT_FAILURE;
        }

        printf("Objective-C availability passed\n");
        return EXIT_SUCCESS;
    }
}
