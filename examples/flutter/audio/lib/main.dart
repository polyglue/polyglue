import 'dart:ui' show AppExitResponse;

import 'package:material_ui/material_ui.dart';

import 'audio_page.dart';
import 'audio_session.dart';
import 'tone.dart';

Future<void> main() async {
  WidgetsFlutterBinding.ensureInitialized();
  final audio = AudioSession.open();

  try {
    final tone = await writeTone();
    AppLifecycleListener(
      onExitRequested: () async {
        try {
          await audio.close();
        } finally {
          await tone.parent.delete(recursive: true);
        }
        return AppExitResponse.exit;
      },
    );
    runApp(
      MaterialApp(
        home: AudioPage(audio: audio, source: tone.uri),
      ),
    );
  } catch (_) {
    await audio.close();
    rethrow;
  }
}
