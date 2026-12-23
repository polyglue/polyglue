import Foundation
import Playback

// Dart calls this C entry point once, so the Swift host sets its player in the shared slot. It returns the C ABI status code.
@_cdecl("flutter_audio_set")
public func setFlutterAudio() -> UInt32 {
    do {
        try ServiceRegistry.set(AudioPlayer.self, FlutterAudioPlayer())
        return PolyGlueStatus.ok.rawValue
    } catch let error as PolyGlueRuntimeError {
        return error.code
    } catch {
        return PolyGlueStatus.providerFailed.rawValue
    }
}

// Dart calls this C entry point to set the Swift layer of the three-layer sample. It returns the C ABI status code.
@_cdecl("flutter_owner_set_platform")
public func setFlutterPlaybackOwner() -> UInt32 {
    do {
        try ServiceRegistry.set(PlaybackOwner.self, FlutterPlaybackOwner())
        return PolyGlueStatus.ok.rawValue
    } catch let error as PolyGlueRuntimeError {
        return error.code
    } catch {
        return PolyGlueStatus.providerFailed.rawValue
    }
}

// The iOS app calls this C entry point on its main thread to read the playback owner through the Swift bindings. The caller frees the name, and null means that no layer set an owner.
@_cdecl("flutter_owner_name")
public func readFlutterPlaybackOwner() -> UnsafeMutablePointer<CChar>? {
    guard let name = try? ServiceRegistry.get(PlaybackOwner.self).owner() else {
        return nil
    }

    return strdup(name)
}
