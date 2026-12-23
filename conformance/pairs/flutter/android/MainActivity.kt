package conformance.pairs.pairs_flutter

import android.os.Bundle
import conformance.pairs.android.ArtHost
import io.flutter.embedding.android.FlutterActivity

/** The activity of the pairs, which connects Java and Kotlin before Flutter starts. */
public class MainActivity : FlutterActivity() {
    override fun onCreate(savedInstanceState: Bundle?) {
        ArtHost.start()
        super.onCreate(savedInstanceState)
    }
}
