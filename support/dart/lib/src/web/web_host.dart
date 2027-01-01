import 'dart:js_interop';
import 'dart:typed_data';

import '../bridge/bridge.dart';
import '../bridge/host.dart';
import '../bridge/module.dart';
import '../bridge/stream_output.dart';
import '../bridge/ticket.dart';
import '../bridge/ticket_kind.dart';
import '../bridge/watched.dart';
import '../polyglue_error.dart';
import '../polyglue_error_details.dart';
import '../polyglue_status.dart';
import 'page_block.dart';
import 'page_host.dart';
import 'settled.dart';
import 'web_stream_output.dart';
import 'web_ticket.dart';

/// Reaches the app binary through the JavaScript of the support folder. Dart and JavaScript attach to the runtime on their own.
final class WebHost implements Host {
  WebHost(this.page, this._bridge);

  // The items that wait in a stream Dart produces.
  static const _streamCapacity = 16;

  final PageHost page;
  final Bridge _bridge;

  /// Releases a ticket the browser collected. A failure has nobody to hear it.
  late final dropping = Finalizer<(TicketKind, Uint8List)>((dropped) => page.release(dropped.$1.name, dropped.$2.toJS));

  /// The classes the IDL names, by their service, with the functions of the interface that own them.
  final _offers = <String, (String, Ticket)>{};

  /// The value of an answer. A failure is thrown.
  static T settle<T extends JSAny?>(Settled<T> answer) {
    if (answer.ok) {
      return answer.value;
    }

    final message = answer.message;
    throw PolyGlueError(PolyGlueStatus.of(answer.status), message == null ? null : PolyGlueErrorDetails(answer.operation ?? '', answer.phase ?? '', message));
  }

  @override
  void verify(Module module) => settle(page.checkContract(module.prefix, module.contract));

  @override
  R call<R>(String function, Ticket? self, Uint8List arguments, R Function(Uint8List bytes) read) => _consume(settle(page.invoke(function, self?.token.toJS, arguments.toJS)), read);

  @override
  Ticket start(String function, Ticket? self, Uint8List arguments) => _own(TicketKind.operation, settle(page.start(function, self?.token.toJS, arguments.toJS)));

  @override
  R take<R>(Ticket operation, R Function(Uint8List bytes) read, {required bool empty}) {
    final block = settle(page.take(operation.token.toJS, !empty));
    return block == null ? read(Uint8List(0)) : _consume(block, read);
  }

  @override
  Ticket implement(String function, int key) => _own(TicketKind.provider, settle(page.implement(function, key)));

  @override
  int keyOf(Uint8List identity) => settle(page.keyOf(identity.toJS)).toDartInt;

  @override
  int identify(Ticket owner, String interface) => settle(page.identify(interface, owner.token.toJS)).toDartInt;

  // A buffer belongs to nobody, and every other ticket fails once Dart closes.
  @override
  Ticket retain(TicketKind kind, Uint8List token) {
    final ticket = _own(kind, settle(page.retain(kind.name, token.toJS)));
    return kind == TicketKind.data ? ticket : _hold(ticket);
  }

  @override
  Ticket adopt(Uint8List token) => _hold(_own(TicketKind.stream, Uint8List.fromList(token).toJS));

  @override
  Ticket weaken(Ticket owner) => _hold(_own(TicketKind.weak, settle(page.weaken(owner.token.toJS))));

  @override
  Ticket? upgrade(Ticket weak) {
    final owner = settle(page.upgrade(weak.token.toJS));
    return owner == null ? null : _hold(_own(TicketKind.provider, owner));
  }

  @override
  bool supports(Ticket owner, String interface) => settle(page.supports(interface, owner.token.toJS)).toDart;

  @override
  void watch(Watched event, Ticket ticket, void Function() ready) => settle(page.watch(event.name, ticket.token.toJS, ((bool _) => ready()).toJS));

  @override
  Ticket subscribe(Ticket source) {
    try {
      return _hold(_own(TicketKind.stream, settle(page.subscribe(source.token.toJS))));
    } finally {
      source.release();
    }
  }

  @override
  void request(Ticket subscription, int count) => settle(page.request(subscription.token.toJS, count));

  @override
  ({bool done, T? item})? next<T>(Ticket subscription, T Function(Uint8List bytes) read) {
    final event = settle(page.next(subscription.token.toJS));

    if (event.pending) {
      return null;
    }

    final block = event.item;
    return block == null ? (done: true, item: null) : (done: false, item: _consume(block, read));
  }

  @override
  void cancel(Ticket subscription) => settle(page.cancelStream(subscription.token.toJS));

  @override
  StreamOutput createStream(void Function() departed) {
    final stream = settle(page.createStream(_streamCapacity));
    return WebStreamOutput(this, _own(TicketKind.stream, stream.producer), _own(TicketKind.stream, stream.source), departed);
  }

  @override
  void setService(String interface, Ticket owner) => settle(page.setService(interface, owner.token.toJS));

  @override
  Ticket getService(String interface) => _hold(_own(TicketKind.provider, settle(page.getService(interface))));

  @override
  void clearService(String interface) => settle(page.clearService(interface));

  @override
  bool containsService(String interface) => settle(page.containsService(interface)).toDart;

  @override
  void offerService(String service, String interface, Ticket owner) => _offers[service] = (interface, owner);

  /// Fills the empty slot of a service with the class the IDL names, at the first call that reaches it.
  void create(String service, String implementation) {
    final offer = _offers[service];

    if (offer == null) {
      final dot = service.lastIndexOf('.');
      final message = '${service.substring(dot + 1)} is implemented in Dart by $implementation, and the app has not used the ${service.substring(0, dot)} package yet. Use it before native code calls this service, or set the service in its slot';
      throw PolyGlueError(PolyGlueStatus.notReady, PolyGlueErrorDetails('', 'create', message));
    }

    final (interface, owner) = offer;
    setService(interface, owner);
  }

  @override
  Ticket allocateData(int size) => _own(TicketKind.data, settle(page.allocateData(size)));

  @override
  Ticket copyData(Uint8List bytes) => _own(TicketKind.data, settle(page.copyData(bytes.toJS)));

  @override
  int dataSize(Ticket data) => settle(page.dataSize(data.token.toJS)).toDartInt;

  @override
  Ticket sliceData(Ticket data, int offset, int length) => _own(TicketKind.data, settle(page.sliceData(data.token.toJS, offset, length)));

  @override
  Uint8List readData(Ticket data) => settle(page.readData(data.token.toJS)).toDart;

  @override
  void writeData(Ticket data, int offset, Uint8List bytes) => settle(page.writeData(data.token.toJS, offset, bytes.toJS));

  @override
  (int, int) dataCopyCount() {
    final count = settle(page.dataCopyCount());
    return (count.copies, count.bytes);
  }

  // A failure waits until the runtime took the bytes back.
  @override
  R borrowData<R>(Ticket data, R Function(Uint8List view) use, {required bool writable}) {
    late R result;
    Object? failure;
    StackTrace? stack;

    void lend(JSUint8Array view) {
      try {
        result = use(view.toDart);
      } catch (error, trace) {
        failure = error;
        stack = trace;
      }
    }

    settle(page.borrowData(data.token.toJS, writable, lend.toJS));
    return failure == null ? result : Error.throwWithStackTrace(failure!, stack!);
  }

  @override
  Ticket lendData(Uint8List view, {required bool writable}) => _own(TicketKind.data, settle(page.lendData(view.toJS, writable)));

  @override
  void revokeData(Ticket data) {
    // An implementation can have released the loan itself.
    if (data.isOpen) {
      settle(page.revokeData(data.token.toJS));
      data.surrender();
    }
  }

  // Closing the attachment clears its services at once, and it stays pending while native code holds an object of Dart.
  @override
  void closeServices() {
    final answer = page.close();

    if (answer.ok || answer.status != PolyGlueStatus.drainPending.code) {
      settle(answer);
    }
  }

  @override
  void detach() => settle(page.close());

  void release(TicketKind kind, Uint8List token) => settle(page.release(kind.name, token.toJS));

  // Reads a block and then releases what owns it.
  R _consume<R>(PageBlock block, R Function(Uint8List bytes) read) {
    try {
      return read(block.bytes.toDart);
    } finally {
      final owner = block.owner;

      if (owner != null) {
        settle(page.release(TicketKind.value.name, owner));
      }
    }
  }

  WebTicket _own(TicketKind kind, JSUint8Array token) {
    final ticket = WebTicket(this, kind, token.toDart);
    _bridge.own(ticket);
    return ticket;
  }

  // A ticket Dart keeps fails once Dart closes. One it cannot hold is released here.
  Ticket _hold(Ticket ticket) {
    try {
      settle(page.hold(ticket.token.toJS));
      return ticket;
    } catch (_) {
      ticket.release();
      rethrow;
    }
  }
}
