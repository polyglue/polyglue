import PolyGlueNativeABI

@_cdecl("polyglue_flutter_audio_set")
public func setFlutterAudio() -> polyglue_status {
    do {
        try ServiceRegistry.set(AudioPlayer.self, FlutterAudioPlayer())
        return POLYGLUE_OK
    } catch let error as PolyGlueRuntimeError {
        return error.code
    } catch {
        return POLYGLUE_PROVIDER_FAILED
    }
}
