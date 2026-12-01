#include "polyglue-native.h"

#include <stdlib.h>

int main(void) {
    const polyglue_stamps_value_point point = {3, -4};

    if (POLYGLUE_STAMPS_RECORD_COUNT != 1 || point.x + point.y != -1) {
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}
