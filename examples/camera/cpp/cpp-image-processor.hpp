#ifndef SAMPLE_CAMERA_CPP_IMAGE_PROCESSOR_HPP
#define SAMPLE_CAMERA_CPP_IMAGE_PROCESSOR_HPP

#include <camera/CameraFrame.hpp>
#include <camera/FrameLayout.hpp>
#include <camera/ImageProcessor.hpp>
#include <cstdint>
#include <polyglue/data-ref.hpp>
#include <span>
#include <utility>

#include "grayscale-pixels.hpp"

namespace sample::camera {

// The C++ provider. Converting a borrowed view or a frame copies the pixels once into a new DataRef, and converting a mutable view copies nothing.
class CppImageProcessor final : public ImageProcessor {
   public:
    polyglue::DataRef process(FrameLayout layout, std::span<const std::uint8_t> data) override {
        GrayscalePixels::validate(layout, GrayscalePixels::bytesPerPixel(layout.format), data.size());
        auto result = polyglue::DataRef::copy(data);
        result.write([&layout](std::span<std::uint8_t> pixels) { GrayscalePixels::convert(layout, pixels); });
        return result;
    }

    void processInPlace(FrameLayout layout, std::span<std::uint8_t> data) override {
        GrayscalePixels::convert(layout, data);
    }

    CameraFrame grayscale(CameraFrame frame) override {
        polyglue::DataRef result;
        frame.data.read([&](std::span<const std::uint8_t> pixels) { result = process(frame.layout, pixels); });
        return CameraFrame{frame.layout, frame.capturedAt, std::move(result)};
    }
};

}  // namespace sample::camera

#endif
