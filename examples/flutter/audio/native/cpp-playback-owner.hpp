#ifndef PLAYBACK_FLUTTER_CPP_PLAYBACK_OWNER_HPP
#define PLAYBACK_FLUTTER_CPP_PLAYBACK_OWNER_HPP

#include <polyglue-native.hpp>
#include <string>

namespace playback::flutter {

// The C++ layer of the three-layer sample. It is the first implementation set, and the platform and Dart layers replace it.
class CppPlaybackOwner final : public ::playback::PlaybackOwner {
   public:
    std::string owner() override {
        return "cpp";
    }
};

}  // namespace playback::flutter

#endif
