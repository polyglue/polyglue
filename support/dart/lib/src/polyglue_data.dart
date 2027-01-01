import 'dart:typed_data';

import 'bridge/bridge.dart';
import 'bridge/ticket.dart';

/// One reference to bytes that every language shares.
///
/// Native code reads or writes the bytes in place. Dart lists live on a movable heap, so they enter and leave through an explicit copy. The collector releases the reference when nothing refers to it, and [release] releases it at once.
final class PolyGlueData {
  /// Wraps a ticket of the runtime. Generated code calls it.
  PolyGlueData.own(this.ticket);

  /// New storage of the given size, filled with zeros.
  factory PolyGlueData.allocate(int size) => PolyGlueData.own(Bridge.current.host.allocateData(size));

  /// A copy of [bytes].
  factory PolyGlueData.copyOf(Uint8List bytes) => PolyGlueData.own(Bridge.current.host.copyData(bytes));

  /// The copies the runtime has made since the process started, and their total size in bytes.
  static (int, int) copyCount() => Bridge.current.host.dataCopyCount();

  /// The ticket of the runtime. Generated code reads it.
  final Ticket ticket;

  /// The number of bytes.
  int get size => Bridge.current.host.dataSize(ticket);

  /// A reference to a range of the same bytes, without a copy.
  PolyGlueData slice(int offset, int length) => PolyGlueData.own(Bridge.current.host.sliceData(ticket, offset, length));

  /// A copy of the bytes.
  Uint8List toBytes() => Bridge.current.host.readData(ticket);

  /// Copies [bytes] into the shared bytes at [offset]. Bytes past the end throw `invalidArgument`. Bytes that another owner also holds are read-only and throw `invalidState`.
  void write(Uint8List bytes, [int offset = 0]) => Bridge.current.host.writeData(ticket, offset, bytes);

  /// A second call does nothing, and a later use throws `staleHandle`. The bytes live on while a slice or another language refers to them.
  void release() => ticket.release();
}
