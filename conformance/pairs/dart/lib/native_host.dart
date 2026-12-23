import 'package:conformance_pairs/conformance_pairs.dart';

import 'src/pairs_run.dart';

/// Runs the pairs from the main program of the process, writes the passed cases to a file and returns the summary.
abstract final class NativeHost {
  static Future<String> runDart(String output) => _run(const PairsRun.dart(), output);

  static Future<String> runFlutter(String output) => _run(const PairsRun.flutter(), output);

  static Future<String> _run(PairsRun pairs, String output) async {
    await pairs.verify();
    Roster.save(output);
    await PolyGlue.close();
    return 'Ordered pairs of ${pairs.hosts.join(', ')} passed';
  }
}
