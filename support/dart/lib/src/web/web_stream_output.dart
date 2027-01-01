import 'dart:js_interop';
import 'dart:typed_data';

import '../bridge/stream_output.dart';
import '../bridge/ticket.dart';
import '../polyglue_error.dart';
import 'page_host.dart';
import 'web_host.dart';

/// The producer of a native stream, which Dart owns until the stream ends.
final class WebStreamOutput implements StreamOutput {
  WebStreamOutput(this._host, this._producer, this.source, void Function() departed) {
    WebHost.settle(_page.watch('departure', _producer.token.toJS, ((bool _) => _finished ? null : departed()).toJS));
  }

  final WebHost _host;
  final Ticket _producer;
  bool _finished = false;

  @override
  final Ticket source;

  PageHost get _page => _host.page;

  @override
  void watch(void Function() ready) => WebHost.settle(_page.watch('demand', _producer.token.toJS, ((bool _) => _finished ? null : ready()).toJS));

  @override
  bool offer(Uint8List bytes) => WebHost.settle(_page.offer(_producer.token.toJS, bytes.toJS)).toDart;

  // A reader that left already ended the stream, which then takes no failure.
  @override
  void finish([PolyGlueError? failure]) {
    _finished = true;
    final producer = _producer.token.toJS;

    if (failure == null) {
      _page.endStream(producer);
    } else {
      final details = failure.details;
      _page.failStream(producer, failure.status.code, details?.operation ?? '', details?.phase ?? '', details?.message ?? '');
    }

    _producer.release();
  }
}
