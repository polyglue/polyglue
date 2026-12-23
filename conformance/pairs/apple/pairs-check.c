#include <stdio.h>

#include "pairs-entry.h"

// The program of the platforms without Dart. Every host is in the app binary or in the Swift library that it opens.
int main(int count, char** arguments) {
    if (count != 2) {
        fputs("The check needs the file of the passed cases\n", stderr);
        return 1;
    }

    if (pairs_run(arguments[1]) != 0) {
        return 1;
    }

    puts("Ordered pairs of c, cpp, objc, swift passed");
    return 0;
}
