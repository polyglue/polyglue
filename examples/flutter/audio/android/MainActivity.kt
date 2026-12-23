package polyglue.example.polyglue_flutter_audio

import io.flutter.embedding.android.FlutterActivity
import io.flutter.embedding.engine.FlutterEngine
import io.flutter.plugin.common.MethodChannel

class MainActivity : FlutterActivity() {
    private var lifecycleChannel: MethodChannel? = null
    private var secondEngine: SecondEngine? = null

    override fun configureFlutterEngine(flutterEngine: FlutterEngine) {
        super.configureFlutterEngine(flutterEngine)
        secondEngine = SecondEngine(applicationContext, flutterEngine.dartExecutor.binaryMessenger)
        lifecycleChannel = MethodChannel(flutterEngine.dartExecutor.binaryMessenger, "polyglue.example/audio-lifecycle").also { channel ->
            channel.setMethodCallHandler { call, result ->
                if (call.method == "close") {
                    PlaybackHost.close { result.success(null) }
                } else {
                    result.notImplemented()
                }
            }
        }
    }

    override fun cleanUpFlutterEngine(flutterEngine: FlutterEngine) {
        lifecycleChannel?.setMethodCallHandler(null)
        lifecycleChannel = null
        secondEngine?.close()
        secondEngine = null
        PlaybackHost.close {}
        super.cleanUpFlutterEngine(flutterEngine)
    }
}
