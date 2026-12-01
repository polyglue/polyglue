package polyglue.example.polyglue_flutter_audio

import polyglue.generated.playback.PlaybackOwner

// The Android platform layer of the three-layer sample. It replaces the C++ layer and is replaced by the Dart layer.
internal class KotlinPlaybackOwner : PlaybackOwner {
    override fun owner(): String = "kotlin"
}
