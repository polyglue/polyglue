import 'dart:typed_data';

/// A ticket of the runtime that Dart owns. The collector releases it when nothing refers to it any more, and [release] releases it at once.
abstract interface class Ticket {
  /// The 32 bytes that name the ticket in a block of values. It fails with a stale handle after the release.
  Uint8List get token;

  bool get isOpen;

  /// A second call does nothing.
  void release();

  /// Gives up the ticket without a release, because native code took it over.
  void surrender();
}
