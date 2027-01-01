import 'dart:async';
import 'dart:convert';
import 'dart:ffi';
import 'dart:typed_data';

import '../bridge/bridge.dart';
import '../bridge/failure.dart';
import '../bridge/host.dart';
import '../bridge/module.dart';
import '../bridge/stream_output.dart';
import '../bridge/ticket.dart';
import '../bridge/ticket_kind.dart';
import '../bridge/watched.dart';
import '../polyglue_error.dart';
import '../polyglue_error_details.dart';
import '../polyglue_status.dart';
import 'dart_attachment.dart';
import 'native_call.dart';
import 'native_completion.dart';
import 'native_functions.dart';
import 'native_memory.dart';
import 'native_stream_output.dart';
import 'native_ticket.dart';
import 'native_token.dart';
import 'native_view.dart';

/// Reaches the app binary through dart:ffi. Each isolate attaches to the runtime on its own.
final class NativeHost implements Host, Finalizable {
  NativeHost(this.library, this.bridge) : functions = NativeFunctions(library) {
    if (_functionsVersion() != _version) {
      throw const PolyGlueError(PolyGlueStatus.incompatibleAbi, PolyGlueErrorDetails('', 'load', 'The app binary was compiled with another version of the PolyGlue support'));
    }

    final invoke = NativeCallable<InvokeFunction>.isolateLocal(_invoke, exceptionalReturn: _internalError);
    final notify = NativeCallable<NotifyFunction>.listener(_notify);

    try {
      memory.using(sizeOf<Pointer<Void>>(), (output) {
        final attached = output.cast<Pointer<DartAttachment>>();
        check(functions.attach(NativeApi.initializeApiDLData, invoke.nativeFunction, notify.nativeFunction, attached, _scope));
        attachment = attached.value;
      });
      check(functions.context(_context, nullptr));
    } catch (_) {
      invoke.close();
      notify.close();
      rethrow;
    }

    _callables = [invoke, notify, _lease];
    _ending.attach(this, attachment.cast(), detach: this);
  }

  // The version of the functions in support/dart/src.
  static const _version = 15;
  static const _internalError = 12;
  static const _tokenSize = 32;

  // The struct `polyglue_service_key` needs less.
  static const _keySize = 64;

  // The longest time in milliseconds that closing waits for native threads that are leaving their last release.
  static const _detachLimit = 10000;

  final DynamicLibrary library;
  final Bridge bridge;
  final NativeFunctions functions;
  late final memory = NativeMemory(functions);

  /// Null once the isolate detached. A ticket can outlive that, and its release then passes none.
  Pointer<DartAttachment> attachment = nullptr;

  /// Releases a ticket the collector dropped, without running Dart code.
  late final dropping = NativeFinalizer(functions.drop);

  // An isolate that ends without closing still holds its services, so its end closes the attachment.
  late final _ending = NativeFinalizer(functions.isolateEnd);
  late final Pointer<NativeToken> _scope = memory.allocate(sizeOf<NativeToken>()).cast();
  late final Pointer<NativeToken> _context = memory.allocate(sizeOf<NativeToken>()).cast();
  late final _lease = NativeCallable<LeaseFunction>.isolateLocal(_enterLease, exceptionalReturn: _internalError);
  late final List<NativeCallable<Function>> _callables;
  final _exports = <String, Pointer<Void>>{};
  final _keys = <String, Pointer<Void>>{};
  final _watches = <int, void Function()>{};
  final _leases = <void Function(NativeView view)>[];

  @override
  void verify(Module module) {
    final int Function(Pointer<Uint8>) compare;

    try {
      compare = library.lookupFunction<Uint32 Function(Pointer<Uint8>), int Function(Pointer<Uint8>)>('${module.prefix}_wire_contract');
    } on ArgumentError {
      throw _incompatible(module.prefix, 'The app binary was not compiled with the generated code of this module');
    }

    final digest = Uint8List.fromList([for (var index = 0; index < module.contract.length; index += 2) int.parse(module.contract.substring(index, index + 2), radix: 16)]);

    if (memory.lending(digest, compare) != PolyGlueStatus.ok.code) {
      throw _incompatible(module.prefix, 'The app binary was compiled from another version of the IDL than this package');
    }
  }

  @override
  R call<R>(String function, Ticket? self, Uint8List arguments, R Function(Uint8List bytes) read) => _call(function, self, arguments, (call) => _consume(call, read));

  @override
  Ticket start(String function, Ticket? self, Uint8List arguments) => _call(function, self, arguments, (call) => _own(TicketKind.operation, call.ref.owner));

  @override
  R take<R>(Ticket operation, R Function(Uint8List bytes) read, {required bool empty}) {
    final ticket = operation as NativeTicket;

    return memory.using(sizeOf<NativeCall>(), (output) {
      final call = output.cast<NativeCall>();
      check(functions.take(attachment, ticket.native, empty ? 1 : 0, call), call.ref.details);
      return _consume(call, read);
    });
  }

  @override
  Ticket implement(String function, int key) => _create(TicketKind.provider, (output, details) => functions.implement(attachment, _export(function).cast(), key, output, details));

  @override
  int keyOf(Uint8List identity) {
    final words = ByteData.sublistView(identity);
    return functions.keyOf(attachment, words.getUint64(0, Endian.host), words.getUint64(8, Endian.host));
  }

  @override
  int identify(Ticket owner, String interface) {
    final ticket = owner as NativeTicket;
    final identify = _export('${interface}_wire_identity').cast<NativeFunction<Uint32 Function(Pointer<NativeToken>, Pointer<Uint64>)>>().asFunction<int Function(Pointer<NativeToken>, Pointer<Uint64>)>();

    return memory.using(_tokenSize + 16, (block) {
      final token = block.cast<NativeToken>()..ref = ticket.native;
      final identity = (token + 1).cast<Uint64>();
      check(identify(token, identity));
      return functions.keyOf(attachment, identity[0], identity[1]);
    });
  }

  @override
  Ticket retain(TicketKind kind, Uint8List token) {
    final retain = switch (kind) {
      TicketKind.weak => functions.retainWeak,
      TicketKind.data => functions.retainData,
      _ => functions.retainProvider,
    };
    final ticket = memory.lending(token, (borrowed) => _create(kind, (output, details) => retain(borrowed.cast<NativeToken>().ref, output, details)));

    // A buffer belongs to nobody, and every other ticket fails once this isolate closes.
    return kind == TicketKind.data ? ticket : _hold(ticket);
  }

  @override
  Ticket adopt(Uint8List token) => _hold(memory.lending(token, (moved) => _own(TicketKind.stream, moved.cast<NativeToken>().ref)));

  @override
  Ticket weaken(Ticket owner) {
    final ticket = owner as NativeTicket;
    return _hold(_create(TicketKind.weak, (output, details) => functions.weaken(ticket.native, output, details)));
  }

  @override
  Ticket? upgrade(Ticket weak) {
    final ticket = weak as NativeTicket;

    return memory.using(_tokenSize + sizeOf<Uint32>(), (block) {
      final owner = block.cast<NativeToken>();
      final present = (owner + 1).cast<Uint32>();
      checking((details) => functions.upgrade(ticket.native, owner, present, details));
      return present.value == 0 ? null : _hold(_own(TicketKind.provider, owner.ref));
    });
  }

  @override
  bool supports(Ticket owner, String interface) {
    final ticket = owner as NativeTicket;

    try {
      checking((details) => functions.supports(attachment, ticket.native, _key(interface), details));
      return true;
    } on PolyGlueError catch (error) {
      if (error.status != PolyGlueStatus.incompatibleContract) {
        rethrow;
      }

      return false;
    }
  }

  @override
  void watch(Watched event, Ticket ticket, void Function() ready) {
    final target = ticket as NativeTicket;
    final watch = event == Watched.operation ? functions.watchOperation : functions.watchItem;
    watching(ready, (key) => watch(attachment, target.native, key));
  }

  @override
  Ticket subscribe(Ticket source) {
    final ticket = source as NativeTicket;
    final subscription = _create(TicketKind.stream, (output, _) => functions.subscribe(attachment, ticket.native, output));

    try {
      return _hold(subscription);
    } finally {
      ticket.release();
    }
  }

  @override
  void request(Ticket subscription, int count) {
    final ticket = subscription as NativeTicket;
    check(functions.request(attachment, ticket.native, count));
  }

  @override
  ({bool done, T? item})? next<T>(Ticket subscription, T Function(Uint8List bytes) read) {
    final ticket = subscription as NativeTicket;

    return memory.using(sizeOf<NativeCall>() + 1, (output) {
      final call = output.cast<NativeCall>();
      final present = (call + 1).cast<Uint8>();
      final status = functions.next(attachment, ticket.native, present, call);

      if (status == PolyGlueStatus.notReady.code) {
        functions.destroyDetails(call.ref.details);
        return null;
      }

      check(status, call.ref.details);
      return present.value == 0 ? (done: true, item: null) : (done: false, item: _consume(call, read));
    });
  }

  @override
  void cancel(Ticket subscription) {
    final ticket = subscription as NativeTicket;
    check(functions.cancel(attachment, ticket.native));
  }

  @override
  StreamOutput createStream(void Function() departed) => memory.using(sizeOf<Pointer<Void>>(), (output) {
    final producer = output.cast<Pointer<Void>>();
    late final Ticket source;
    final key = watching(departed, (key) {
      source = _create(TicketKind.stream, (token, _) => functions.createStream(attachment, key, producer, token));
      return PolyGlueStatus.ok.code;
    });
    return NativeStreamOutput(this, producer.value, source, key);
  });

  @override
  void setService(String interface, Ticket owner) {
    final ticket = owner as NativeTicket;
    check(functions.setService(attachment, _key(interface), ticket.native));
  }

  @override
  Ticket getService(String interface) => _hold(_create(TicketKind.provider, (output, _) => functions.getService(_key(interface), output)));

  @override
  void clearService(String interface) => check(functions.clearService(attachment, _key(interface)));

  @override
  bool containsService(String interface) => memory.using(1, (output) {
    final present = output.cast<Uint8>();
    check(functions.containsService(_key(interface), present));
    return present.value != 0;
  });

  @override
  void offerService(String service, String interface, Ticket owner) {
    final ticket = owner as NativeTicket;
    check(functions.offerService(attachment, _key(interface), ticket.native));
    ticket.surrender();
  }

  @override
  Ticket allocateData(int size) => _create(TicketKind.data, (output, details) => functions.allocateData(_context.ref, size, output, details));

  @override
  Ticket copyData(Uint8List bytes) => memory.viewing(bytes, (view) => _create(TicketKind.data, (output, details) => functions.copyData(_context.ref, view, output, details)));

  @override
  int dataSize(Ticket data) {
    final ticket = data as NativeTicket;

    return memory.using(sizeOf<Uint64>(), (output) {
      final size = output.cast<Uint64>();
      checking((details) => functions.dataSize(ticket.native, size, details));
      return size.value;
    });
  }

  @override
  Ticket sliceData(Ticket data, int offset, int length) {
    final ticket = data as NativeTicket;
    return _create(TicketKind.data, (output, details) => functions.sliceData(ticket.native, offset, length, output, details));
  }

  @override
  Uint8List readData(Ticket data) => _leasing(data, (view) => Uint8List.fromList(view.bytes), writable: false);

  @override
  void writeData(Ticket data, int offset, Uint8List bytes) => _leasing(data, (view) {
    if (offset < 0 || offset + bytes.length > view.size) {
      throw const PolyGlueError(PolyGlueStatus.invalidArgument);
    }

    view.bytes.setAll(offset, bytes);
  }, writable: true);

  @override
  (int, int) dataCopyCount() => memory.using(2 * sizeOf<Uint64>(), (output) {
    final counts = output.cast<Uint64>();
    functions.dataCopyCount(counts, counts + 1);
    return (counts[0], counts[1]);
  });

  @override
  R borrowData<R>(Ticket data, R Function(Uint8List view) use, {required bool writable}) => _leasing(data, (view) => use(Uint64List.fromList([view.address, view.size]).buffer.asUint8List()), writable: writable);

  @override
  Ticket lendData(Uint8List view, {required bool writable}) {
    final words = ByteData.sublistView(view);
    final address = Pointer<Uint8>.fromAddress(words.getUint64(0, Endian.host));
    return _create(TicketKind.data, (output, details) => functions.lendData(_context.ref, address, words.getUint64(8, Endian.host), writable ? 1 : 0, output, details));
  }

  @override
  void revokeData(Ticket data) {
    final ticket = data as NativeTicket;

    // An implementation can have released the loan itself.
    if (ticket.isOpen) {
      checking((details) => functions.revokeData(ticket.native, details));
      ticket.surrender();
    }
  }

  @override
  void closeServices() => check(functions.closeServices(attachment));

  @override
  void detach() {
    check(functions.detach(attachment, _detachLimit));
    attachment = nullptr;
    _ending.detach(this);

    for (final callable in _callables) {
      callable.close();
    }

    [..._keys.values, _scope.cast<Void>(), _context.cast<Void>()].forEach(memory.free);
  }

  void release(TicketKind kind, NativeToken token) => check(functions.release(attachment, kind.index, token));

  /// Runs [ready] once, when the watch that [arm] sets with the key ends.
  int watching(void Function() ready, int Function(int key) arm) {
    final key = bridge.nextKey();
    _watches[key] = ready;

    try {
      check(arm(key));
    } catch (_) {
      _watches.remove(key);
      rethrow;
    }

    return key;
  }

  void unwatch(int key) => _watches.remove(key);

  /// Throws the failure of a function, whose details this takes.
  void check(int status, [Pointer<Void>? details]) {
    if (status == PolyGlueStatus.ok.code) {
      return;
    }

    throw PolyGlueError(PolyGlueStatus.of(status), details == null || details == nullptr ? null : _adopt(details));
  }

  /// Checks a function that writes the details of its failure. With [waiting], not being ready is an answer and no failure.
  int checking(int Function(Details details) call, {bool waiting = false}) => memory.using(sizeOf<Pointer<Void>>(), (output) {
    final details = output.cast<Pointer<Void>>();
    final status = call(details);

    if (waiting && status == PolyGlueStatus.notReady.code) {
      functions.destroyDetails(details.value);
    } else {
      check(status, details.value);
    }

    return status;
  });

  PolyGlueErrorDetails _adopt(Pointer<Void> details) {
    String read(NativeView Function(Pointer<Void>) part) => utf8.decode(part(details).bytes, allowMalformed: true);

    try {
      return PolyGlueErrorDetails(read(functions.detailsOperation), read(functions.detailsPhase), read(functions.detailsMessage));
    } finally {
      functions.destroyDetails(details);
    }
  }

  R _call<R>(String function, Ticket? self, Uint8List arguments, R Function(Pointer<NativeCall> call) finish) {
    final owner = self as NativeTicket?;

    return memory.using(sizeOf<NativeCall>() + arguments.length, (block) {
      final call = block.cast<NativeCall>();
      final data = (call + 1).cast<Uint8>();
      data.asTypedList(arguments.length).setAll(0, arguments);

      if (owner != null) {
        call.ref.self = owner.native;
      }

      call.ref.arguments.address = data.address;
      call.ref.arguments.size = arguments.length;
      check(functions.call(attachment, _export(function).cast(), call), call.ref.details);
      return finish(call);
    });
  }

  // Reads the block of a result and then releases what owns it.
  R _consume<R>(Pointer<NativeCall> call, R Function(Uint8List bytes) read) {
    try {
      return read(call.ref.result.bytes);
    } finally {
      final owner = call.ref.owner;

      if (owner.words[3] != 0) {
        release(TicketKind.value, owner);
      }
    }
  }

  Ticket _create(TicketKind kind, int Function(Pointer<NativeToken> output, Details details) create) => memory.using(_tokenSize, (block) {
    final token = block.cast<NativeToken>();
    checking((details) => create(token, details));
    return _own(kind, token.ref);
  });

  NativeTicket _own(TicketKind kind, NativeToken token) {
    final data = memory.allocate(sizeOf<NativeTicketData>()).cast<NativeTicketData>();
    data.ref.token = token;
    final ticket = NativeTicket(this, kind, data);
    bridge.own(ticket);
    return ticket;
  }

  // A ticket this isolate keeps fails once it closes. One it cannot hold is released here.
  Ticket _hold(Ticket owned) {
    final ticket = owned as NativeTicket;

    try {
      checking((details) => functions.hold(_scope.ref, ticket.native, details));
      return ticket;
    } catch (_) {
      ticket.release();
      rethrow;
    }
  }

  Pointer<Void> _export(String name) => _exports[name] ??= _find(name);

  Pointer<Void> _find(String name) {
    try {
      return library.lookup<Void>(name);
    } on ArgumentError {
      throw _incompatible(name, 'The app binary does not have this function');
    }
  }

  int _functionsVersion() {
    try {
      return functions.abi();
    } on ArgumentError {
      return 0;
    }
  }

  // The key of a service, which the module writes.
  Pointer<Void> _key(String interface) => _keys[interface] ??= _writeKey(interface);

  Pointer<Void> _writeKey(String interface) {
    final write = _export('${interface}_wire_key').cast<NativeFunction<Void Function(Pointer<Void>)>>().asFunction<void Function(Pointer<Void>)>();
    final key = memory.allocate(_keySize);
    write(key);
    return key;
  }

  static PolyGlueError _incompatible(String name, String message) => PolyGlueError(PolyGlueStatus.incompatibleContract, PolyGlueErrorDetails(name, 'load', message));

  // Runs [use] while the runtime lends the bytes of a buffer. A failure waits until the runtime took them back.
  R _leasing<R>(Ticket data, R Function(NativeView view) use, {required bool writable}) {
    final ticket = data as NativeTicket;
    final lease = writable ? functions.writeData : functions.readData;
    late R result;
    Object? failure;
    StackTrace? stack;

    _leases.add((view) {
      try {
        result = use(view);
      } catch (error, trace) {
        failure = error;
        stack = trace;
      }
    });
    final depth = _leases.length;

    try {
      checking((details) => lease(ticket.native, _lease.nativeFunction, nullptr, details));
    } finally {
      _leases.length = depth - 1;
    }

    return failure == null ? result : Error.throwWithStackTrace(failure!, stack!);
  }

  int _enterLease(Pointer<Void> cookie, NativeView view) {
    _leases.last(view);
    return PolyGlueStatus.ok.code;
  }

  // Runs one call that native code makes to a Dart object. An async one returns at once and ends its job later.
  int _invoke(int key, int method, Pointer<Uint8> arguments, int size, Pointer<Void> request, Pointer<Void> job) {
    final block = size == 0 ? Uint8List(0) : arguments.asTypedList(size);

    if (job != nullptr) {
      _start(key, method, block, NativeCompletion(this, job));
      return PolyGlueStatus.ok.code;
    }

    try {
      bridge.object(key).call(method, block, (bytes) => memory.lending(bytes, (data) => check(functions.answer(request, data, bytes.length))));
      return PolyGlueStatus.ok.code;
    } catch (error) {
      final failure = Failure.of(error);
      final details = failure.details!;
      memory.texting(details.operation, (operation) => memory.texting(details.phase, (phase) => memory.texting(details.message, (message) => functions.refuse(request, failure.status.code, operation, phase, message))));
      return failure.status.code;
    }
  }

  void _start(int key, int method, Uint8List arguments, NativeCompletion completion) {
    try {
      unawaited(bridge.object(key).start(method, arguments, completion));
    } on PolyGlueError catch (error) {
      completion.fail(error);
    }
  }

  // Key 0 tells of queued calls, a key of a watch of its end, and the key of an object that its last owner is gone.
  void _notify(int key) {
    if (key == 0) {
      if (attachment != nullptr) {
        functions.run(attachment);
      }

      return;
    }

    final ready = _watches.remove(key);

    if (ready != null) {
      ready();
    } else {
      bridge.drop(key);
    }
  }
}
