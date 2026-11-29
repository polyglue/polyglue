import 'package:material_ui/material_ui.dart';

import 'audio_session.dart';

final class AudioPage extends StatefulWidget {
  const AudioPage({required this.audio, required this.source, super.key});

  final AudioSession audio;
  final Uri source;

  @override
  State<AudioPage> createState() => _AudioPageState();
}

final class _AudioPageState extends State<AudioPage> {
  bool _busy = false;
  String _status = 'Ready';

  Future<void> _run(Future<void> Function() call, String status) async {
    if (_busy) {
      return;
    }

    setState(() => _busy = true);
    var next = status;
    try {
      await call();
    } catch (_) {
      next = 'Playback failed';
    }

    if (mounted) {
      setState(() {
        _busy = false;
        _status = next;
      });
    }
  }

  @override
  Widget build(BuildContext context) {
    return Scaffold(
      appBar: AppBar(title: const Text('Audio Player')),
      body: Center(
        child: Column(
          mainAxisSize: MainAxisSize.min,
          children: [
            Text(_status),
            const SizedBox(height: 16),
            Row(
              mainAxisSize: MainAxisSize.min,
              children: [
                FilledButton(onPressed: _busy ? null : () => _run(() => widget.audio.play(widget.source), 'Playing'), child: const Text('Play')),
                const SizedBox(width: 8),
                OutlinedButton(onPressed: _busy ? null : () => _run(widget.audio.pause, 'Paused'), child: const Text('Pause')),
              ],
            ),
          ],
        ),
      ),
    );
  }
}
