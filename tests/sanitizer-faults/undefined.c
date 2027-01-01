#include <limits.h>

// This program must fail under UndefinedBehaviorSanitizer with a signed integer overflow.
int main(void) {
    volatile int value = INT_MAX;
    value += 1;
    return value == 0;
}
