#include <stdlib.h>

// This program must fail under LeakSanitizer because the allocation is never released.
static void* volatile retained = NULL;

int main(void) {
    retained = malloc(64);
    retained = NULL;
    return 0;
}
