import 'package:flutter_test/flutter_test.dart';
import 'package:integration_test/integration_test.dart';
import 'package:material_ui/material_ui.dart';
import 'package:polyglue_flutter_audio/audio_page.dart';
import 'package:polyglue_flutter_audio/audio_session.dart';
import 'package:polyglue_flutter_audio/owner_layers.dart';
import 'package:polyglue_flutter_audio/tone.dart';
import 'package:playback/playback.dart';

Future<void> _expectStatus(WidgetTester tester, String message) async {
  final expected = find.text(message);
  final failure = find.text('Playback failed');
  final elapsed = Stopwatch()..start();

  do {
    await tester.pump(const Duration(milliseconds: 20));
    expect(failure, findsNothing, reason: 'The audio command failed while waiting for $message.');
  } while (expected.evaluate().isEmpty && elapsed.elapsed < const Duration(seconds: 30));

  expect(expected, findsOneWidget, reason: 'The audio command did not render $message within 30 seconds.');
}

Matcher _fails(PolyGlueStatus status) => throwsA(isA<PolyGlueError>().having((error) => error.status, 'status', status));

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
    await expectLater(audio.play(Uri.parse('https://example.invalid/tone.wav')), throwsA(isA<PolyGlueError>().having((error) => error.status, 'status', PolyGlueStatus.invalidArgument)));

    await audio.close();
    final reopened = AudioSession.open();
    addTearDown(reopened.close);
    await reopened.play(tone.uri);
    await reopened.pause();
    await tester.pumpWidget(const SizedBox.shrink());
  });

  testWidgets('C++, the platform and Dart take turns as the playback owner', (tester) async {
    final layers = OwnerLayers.open();

    try {
      final owner = ServiceRegistry.get<PlaybackOwner>();
      expect(owner.owner, _fails(PolyGlueStatus.missingService), reason: 'The slot starts empty');

      layers.setCpp();
      expect(owner.owner(), 'cpp', reason: 'A reference taken before the first set reaches the C++ layer');
      layers.setPlatform();
      expect(owner.owner(), layers.platform, reason: 'The platform layer replaces the C++ layer for every caller');
      ServiceRegistry.set<PlaybackOwner>(DartPlaybackOwner());
      expect(owner.owner(), 'dart', reason: 'The Dart layer replaces the platform layer');

      ServiceRegistry.clear<PlaybackOwner>();
      expect(owner.owner, _fails(PolyGlueStatus.missingService), reason: 'Clearing the Dart layer never brings back the hidden platform layer');
      layers.setPlatform();
      expect(owner.owner(), layers.platform, reason: 'Only an explicit set restores a layer');

      expect(ServiceRegistry.get<PlaybackOwner>().owner(), layers.platform, reason: 'A new reference reaches the same slot');
      ServiceRegistry.set<PlaybackOwner>(DartPlaybackOwner());
      expect(owner.owner(), 'dart', reason: 'Setting the Dart layer again replaces the restored platform layer');
      layers.setCpp();
      expect(owner.owner(), 'cpp', reason: 'C++ replaces the Dart layer for every caller');
    } finally {
      ServiceRegistry.clear<PlaybackOwner>();
    }
  });
}
