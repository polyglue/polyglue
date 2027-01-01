#include <stdlib.h>

// This program must fail under AddressSanitizer with a heap use after free.
int main(void) {
    int* value = malloc(sizeof(*value));
    *value = 1;
    free(value);
    return *value;
}
