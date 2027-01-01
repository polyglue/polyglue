#include <memory>

#include "cpp-image-processor.hpp"

namespace sample::camera {

std::shared_ptr<ImageProcessor> ImageProcessor::create() {
    return std::make_shared<CppImageProcessor>();
}

}  // namespace sample::camera
