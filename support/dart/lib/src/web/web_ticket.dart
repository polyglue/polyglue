import 'dart:typed_data';

import '../bridge/ticket.dart';
import '../bridge/ticket_kind.dart';
import '../polyglue_error.dart';
import '../polyglue_status.dart';
import 'web_host.dart';

/// A ticket whose bytes Dart keeps, and which the browser releases when it collects the owner.
final class WebTicket implements Ticket {
  WebTicket(this._host, this._kind, this._token) {
    _host.dropping.attach(this, (_kind, _token), detach: this);
  }

  final WebHost _host;
  final TicketKind _kind;
  final Uint8List _token;
  bool _open = true;

  @override
  Uint8List get token => _open ? _token : throw const PolyGlueError(PolyGlueStatus.staleHandle);

  @override
  bool get isOpen => _open;

  @override
  void release() {
    if (_open) {
      surrender();
      _host.release(_kind, _token);
    }
  }

  @override
  void surrender() {
    _open = false;
    _host.dropping.detach(this);
  }
}
