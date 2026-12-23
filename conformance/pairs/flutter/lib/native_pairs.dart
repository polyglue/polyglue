import 'dart:io';

import 'package:flutter/foundation.dart';
import 'package:pairs_host/native_host.dart';

/// Runs the pairs of the process, writes the passed cases to a file and ends the app. PAIRS_OUTPUT names the file on the desktop. A mobile app sees no environment and writes in its own temporary folder.
Future<void> runPairs() async {
  try {
    await _report(await NativeHost.runFlutter(Platform.isAndroid || Platform.isIOS ? '${Directory.systemTemp.path}/pairs.txt' : Platform.environment['PAIRS_OUTPUT']!));
    exit(0);
  } catch (error, stack) {
    await _report('$error\n$stack');
    exit(1);
  }
}

// Android keeps only what an app prints, and iOS shows only its standard output on the console.
Future<void> _report(String message) async {
  if (Platform.isAndroid) {
    debugPrintSynchronously(message);
    return;
  }

  stdout.writeln(message);
  await stdout.flush();
}
