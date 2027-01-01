import 'dart:typed_data';

import '../polyglue_error.dart';
import 'ticket.dart';

/// The end of a native stream that a Dart stream feeds.
abstract interface class StreamOutput {
  /// The end that native code reads.
  Ticket get source;

  /// Calls [ready] once the reader asks for an item.
  void watch(void Function() ready);

  /// Offers one item, and answers false when it must wait for the reader.
  bool offer(Uint8List bytes);

  /// Ends the stream, with the failure of its producer when it has one.
  void finish([PolyGlueError? failure]);
}
