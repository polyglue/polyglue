import 'package:studio/studio.dart';

/// The palette the IDL names. Native code creates it on the isolate that first used the module, the first time it calls the palette's service.
final class DartPalette implements Palette {
  DartPalette() {
    count++;
  }

  /// The palettes this isolate created.
  static int count = 0;

  @override
  int created() => count;
}

/// The frame the IDL names. Its constructor fails, so native code receives the constructor's message.
final class DartFrame implements Frame {
  DartFrame() {
    throw StateError('the frame has no nail');
  }

  @override
  String hang() => 'hung';
}
