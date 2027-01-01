#ifndef SAMPLE_CAMERA_GRAYSCALE_PIXELS_HPP
#define SAMPLE_CAMERA_GRAYSCALE_PIXELS_HPP

#include <camera/FrameLayout.hpp>
#include <camera/PixelFormat.hpp>
#include <cstddef>
#include <cstdint>
#include <polyglue/runtime-error.hpp>
#include <span>

namespace sample::camera {

// Checks a frame's geometry against its buffer and converts its pixels to grayscale in place. Alpha and the padding after each row never change.
class GrayscalePixels {
   public:
    static void convert(const FrameLayout& layout, std::span<std::uint8_t> pixels) {
        const auto bytes = GrayscalePixels::bytesPerPixel(layout.format);
        GrayscalePixels::validate(layout, bytes, pixels.size());
        const auto red = layout.format == PixelFormat::Bgra8 ? 2 : 0;
        const auto blue = layout.format == PixelFormat::Bgra8 ? 0 : 2;

        for (std::int64_t row = 0; row < layout.height; ++row) {
            auto* line = pixels.data() + row * layout.stride;

            for (std::int64_t column = 0; column < layout.width; ++column) {
                auto* pixel = line + column * bytes;
                const auto gray = static_cast<std::uint8_t>((77 * pixel[red] + 150 * pixel[1] + 29 * pixel[blue] + 128) >> 8);
                pixel[0] = gray;
                pixel[1] = gray;
                pixel[2] = gray;
            }
        }
    }

    // The last row needs no padding, so a tight buffer ends right after its last pixel.
    static void validate(const FrameLayout& layout, std::int64_t bytes, std::size_t size) {
        const auto row = static_cast<std::int64_t>(layout.width) * bytes;

        if (layout.width <= 0 || layout.height <= 0 || layout.stride < row) {
            throw polyglue::RuntimeError(polyglue::Status::InvalidArgument);
        }

        const auto needed = static_cast<std::int64_t>(layout.stride) * (layout.height - 1) + row;

        if (static_cast<std::uint64_t>(needed) > size) {
            throw polyglue::RuntimeError(polyglue::Status::InvalidArgument);
        }
    }

    static std::int64_t bytesPerPixel(PixelFormat format) {
        return format == PixelFormat::Rgb8 ? 3 : 4;
    }
};

}  // namespace sample::camera

#endif
