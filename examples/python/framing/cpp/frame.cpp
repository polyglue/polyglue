#include <cstdint>
#include <framing/framing.hpp>

int64_t framing::Frame::area(int32_t width, int32_t height) {
    return static_cast<int64_t>(width) * height;
}
