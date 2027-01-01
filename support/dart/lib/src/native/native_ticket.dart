import 'dart:ffi';
import 'dart:typed_data';

import '../bridge/ticket.dart';
import '../bridge/ticket_kind.dart';
import '../polyglue_error.dart';
import '../polyglue_status.dart';
import 'native_host.dart';
import 'native_token.dart';

/// The struct `polyglue::dart::Ticket`.
final class NativeTicketData extends Struct {
  external NativeToken token;

  @Uint64()
  external int kind;
}

/// A ticket in native memory, which a native finalizer releases when the collector drops it.
final class NativeTicket implements Ticket, Finalizable {
  NativeTicket(this._host, this._kind, this._data) {
    _data.ref.kind = _kind.index;
    _host.dropping.attach(this, _data.cast(), detach: this);
  }

  static const _tokenSize = 32;

  final NativeHost _host;
  final TicketKind _kind;
  Pointer<NativeTicketData> _data;

  /// The struct a call passes.
  NativeToken get native => isOpen ? _data.ref.token : throw const PolyGlueError(PolyGlueStatus.staleHandle);

  @override
  Uint8List get token => isOpen ? Uint8List.fromList(_data.cast<Uint8>().asTypedList(_tokenSize)) : throw const PolyGlueError(PolyGlueStatus.staleHandle);

  @override
  bool get isOpen => _data != nullptr;

  @override
  void release() {
    if (!isOpen) {
      return;
    }

    // The release can run code of the app, which finds the ticket closed.
    final data = _forget();

    try {
      _host.release(_kind, data.ref.token);
    } finally {
      _host.memory.free(data.cast());
    }
  }

  @override
  void surrender() {
    if (isOpen) {
      _host.memory.free(_forget().cast());
    }
  }

  Pointer<NativeTicketData> _forget() {
    final data = _data;
    _data = nullptr;
    _host.dropping.detach(this);
    return data;
  }
}
