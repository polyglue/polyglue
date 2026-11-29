import 'package:flutter_test/flutter_test.dart';
import 'package:integration_test/integration_test.dart';
import 'package:material_ui/material_ui.dart';
import 'package:polyglue_flutter_audio/audio_page.dart';
import 'package:polyglue_flutter_audio/audio_session.dart';
import 'package:polyglue_flutter_audio/tone.dart';
import 'package:polyglue_generated_playback/polyglue.dart';

Future<void> _expectStatus(WidgetTester tester, String message) async {
  final deadline = Stopwatch()..start();
  while (find.text(message).evaluate().isEmpty && deadline.elapsed < const Duration(seconds: 5)) {
    await tester.pump();
    await Future<void>.delayed(const Duration(milliseconds: 20));
  }
  expect(find.text(message), findsOneWidget);
}

void main() {
  final binding = IntegrationTestWidgetsFlutterBinding.ensureInitialized();
  setUpAll(() => binding.platformDispatcher.semanticsEnabledTestValue = true);
  tearDownAll(binding.platformDispatcher.clearSemanticsEnabledTestValue);

  testWidgets('Flutter plays and pauses through the platform provider', (tester) async {
    final tone = await writeTone();
    addTearDown(() => tone.parent.delete(recursive: true));
    final audio = AudioSession.open();
    addTearDown(audio.close);

    await tester.pumpWidget(
      MaterialApp(
        home: AudioPage(audio: audio, source: tone.uri),
      ),
    );
    await tester.tap(find.text('Play'));
    await _expectStatus(tester, 'Playing');
    await tester.tap(find.text('Pause'));
    await _expectStatus(tester, 'Paused');
    await expectLater(audio.play(Uri.parse('https://example.invalid/tone.wav')), throwsA(isA<PolyGlueError>().having((error) => error.status, 'status', 1)));

    await audio.close();
    final reopened = AudioSession.open();
    addTearDown(reopened.close);
    await reopened.play(tone.uri);
    await reopened.pause();
    await tester.pumpWidget(const SizedBox.shrink());
  });
}
