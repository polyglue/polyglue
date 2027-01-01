import 'dart:typed_data';

import 'module.dart';
import 'stream_output.dart';
import 'ticket.dart';
import 'ticket_kind.dart';
import 'watched.dart';

/// The platform below the bridge: dart:ffi on native platforms and the JavaScript support on the web. A block of bytes it hands to a function is valid only until that function returns.
abstract interface class Host {
  /// Fails when the app binary was compiled from another IDL than the module.
  void verify(Module module);

  R call<R>(String function, Ticket? self, Uint8List arguments, R Function(Uint8List bytes) read);

  /// Starts an async call and returns its operation.
  Ticket start(String function, Ticket? self, Uint8List arguments);

  /// Reads the result of a finished operation, which is empty for a method without one.
  R take<R>(Ticket operation, R Function(Uint8List bytes) read, {required bool empty});

  /// Makes the owner of the Dart object with a key.
  Ticket implement(String function, int key);

  /// The key of the Dart object behind the 16 bytes that follow the token of an interface, or 0 for any other object.
  int keyOf(Uint8List identity);

  /// The key of the Dart object behind an owner of an interface, named by its functions, or 0 for any other object.
  int identify(Ticket owner, String interface);

  /// A ticket of its own for a token that a block of values lends.
  Ticket retain(TicketKind kind, Uint8List token);

  /// Takes over the token of a stream source, which moves to its reader.
  Ticket adopt(Uint8List token);

  Ticket weaken(Ticket owner);

  /// An owner while the object of a weak ticket lives, or null.
  Ticket? upgrade(Ticket weak);

  /// Whether the object of an owner also has another interface, named by its functions.
  bool supports(Ticket owner, String interface);

  void watch(Watched event, Ticket ticket, void Function() ready);

  Ticket subscribe(Ticket source);

  void request(Ticket subscription, int count);

  /// The next item of a stream, or null when nothing is there yet.
  ({bool done, T? item})? next<T>(Ticket subscription, T Function(Uint8List bytes) read);

  void cancel(Ticket subscription);

  /// Creates a native stream, which calls [departed] once when its reader leaves.
  StreamOutput createStream(void Function() departed);

  void setService(String interface, Ticket owner);

  Ticket getService(String interface);

  void clearService(String interface);

  bool containsService(String interface);

  /// Takes the owner of a class the IDL names for a service such as `shop.Cart`, which the first call through the empty slot of its interface sets.
  void offerService(String service, String interface, Ticket owner);

  Ticket allocateData(int size);

  Ticket copyData(Uint8List bytes);

  int dataSize(Ticket data);

  Ticket sliceData(Ticket data, int offset, int length);

  Uint8List readData(Ticket data);

  void writeData(Ticket data, int offset, Uint8List bytes);

  (int, int) dataCopyCount();

  /// Lends the bytes of a buffer for one call, as the 16 bytes of a view that are valid until [use] returns.
  R borrowData<R>(Ticket data, R Function(Uint8List view) use, {required bool writable});

  /// Makes a ticket of a view that a caller lends, which [revokeData] ends when the call returns.
  Ticket lendData(Uint8List view, {required bool writable});

  void revokeData(Ticket data);

  /// Clears the services Dart set and releases what they held.
  void closeServices();

  /// Leaves the runtime once native code holds no Dart object any more.
  void detach();
}
