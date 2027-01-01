#include <paint/color.h>

#include <paint/Color.hpp>

// A target finds the C and the C++ headers of a module that has only enums, because the C code of other modules includes them.
int main() {
    return static_cast<int>(paint::Color::Red) == PAINT_COLOR_RED ? 0 : 1;
}
