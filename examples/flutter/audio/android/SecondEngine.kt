package polyglue.example.polyglue_flutter_audio

import android.content.Context
import android.os.Handler
import android.os.Looper
import io.flutter.FlutterInjector
import io.flutter.embedding.engine.FlutterEngine
import io.flutter.embedding.engine.dart.DartExecutor.DartEntrypoint
import io.flutter.plugin.common.BinaryMessenger
import io.flutter.plugin.common.MethodChannel
import playback.PlaybackOwner
import playback.get
import polyglue.support.PolyGlueRuntimeError
import polyglue.support.kotlin.ServiceRegistry

// Starts and ends a second Flutter engine for the integration test, and reads the playback owner on the main thread.
internal class SecondEngine(private val context: Context, messenger: BinaryMessenger) {
    private val main = Handler(Looper.getMainLooper())
    private val channel = MethodChannel(messenger, "polyglue.example/engines")
    private var engine: FlutterEngine? = null

    init {
        channel.setMethodCallHandler { call, result ->
            // The next turn of the main thread runs no Dart code, as a tap on a native button does.
            main.post {
                when (call.method) {
                    "start" -> result.success(start())
                    "stop" -> result.success(stop())
                    "owner" -> result.success(owner())
                    else -> result.notImplemented()
                }
            }
        }
    }

    fun close() {
        channel.setMethodCallHandler(null)
        stop()
    }

    private fun start(): Boolean {
        val bundle = FlutterInjector.instance().flutterLoader().findAppBundlePath()
        val entrypoint = DartEntrypoint(bundle, "package:polyglue_flutter_audio/second_engine.dart", "runSecondEngine")
        engine = FlutterEngine(context).also { it.dartExecutor.executeDartEntrypoint(entrypoint) }
        return true
    }

    private fun stop(): Boolean {
        engine?.destroy()
        engine = null
        return true
    }

    private fun owner(): String? =
        try {
            ServiceRegistry.get(PlaybackOwner::class).owner()
        } catch (error: PolyGlueRuntimeError) {
            null
        }
}
