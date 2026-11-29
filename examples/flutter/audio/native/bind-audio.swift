import PolyGlueNativeABI

@_cdecl("pg_flutter_audio_bind")
public func bindFlutterAudio(_ context: UnsafePointer<pg_token>?, _ output: UnsafeMutablePointer<pg_token>?) -> pg_status {
    guard let context, let output else {
        return PG_INVALID_ARGUMENT
    }

    do {
        let provider = try bind(FlutterAudioPlayer(), in: context.pointee)
        let owner = try provider.retainNativeOwner()
        do {
            try provider.close()
        } catch {
            _ = pg_provider_release(owner)
            throw error
        }
        output.pointee = owner
        return PG_OK
    } catch let error as PolyGlueRuntimeError {
        return error.status
    } catch {
        return PG_PROVIDER_FAILED
    }
}
