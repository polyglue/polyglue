#include <stamps/point.h>
#include <stdlib.h>

int main(void) {
    const stamps_point point = {3, -4};

    if (STAMPS_RECORD_COUNT != 1 || point.x + point.y != -1) {
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}
