import PolyGlueNativeABI

@_cdecl("polyglue_flutter_audio_bind")
public func bindFlutterAudio(_ context: UnsafePointer<polyglue_token>?, _ output: UnsafeMutablePointer<polyglue_token>?) -> polyglue_status {
    guard let context, let output else {
        return POLYGLUE_INVALID_ARGUMENT
    }

    do {
        let provider = try bind(FlutterAudioPlayer(), in: context.pointee)
        let owner = try provider.retainNativeOwner()
        do {
            try provider.close()
        } catch {
            _ = polyglue_provider_release(owner)
            throw error
        }
        output.pointee = owner
        return POLYGLUE_OK
    } catch let error as PolyGlueRuntimeError {
        return error.status
    } catch {
        return POLYGLUE_PROVIDER_FAILED
    }
}
