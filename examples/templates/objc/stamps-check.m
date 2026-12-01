#import <Foundation/Foundation.h>

#import "polyglue-objc.h"

int main(void) {
    @autoreleasepool {
        PolyGlueStampsPoint *point = [[PolyGlueStampsPoint alloc] initWithX:3 y:-4];

        if (PolyGlueStampsRecordCount != 1 || point.x + point.y != -1) {
            return EXIT_FAILURE;
        }
    }

    return EXIT_SUCCESS;
}
