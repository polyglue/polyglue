#import <Foundation/Foundation.h>
#import "stamps-point.h"

int main(void) {
    @autoreleasepool {
        StampsPoint *point = [[StampsPoint alloc] initWithX:3 y:-4];

        if (StampsPointFieldCount != 2 || point.x + point.y != -1) {
            return EXIT_FAILURE;
        }
    }

    return EXIT_SUCCESS;
}
