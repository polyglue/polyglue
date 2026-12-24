part of 'polyglue_data.dart';

/// Owns one reference to shared native bytes.
///
/// Passing it to a `DataRef`, `DataView` or `MutableDataView` parameter never copies the bytes: native code reads or writes them in place for the call. Dart bytes live on a movable heap, so they enter and leave only through an explicit copy.
///
/// The collector releases the reference once nothing refers to it, and [release] releases it at once.
final class PolyGlueData implements Finalizable {
  PolyGlueData._(this._natives, this._handle, this._borrowed) {
    _finalizer.attach(this, _handle.cast(), detach: this);
  }

  /// New zero-filled storage of the given size, owned by the process runtime.
  factory PolyGlueData.allocate(int size) {
    final natives = _DataNatives.instance;
    return natives.create((owner) => natives.allocate(size, owner));
  }

  /// An explicit snapshot of the bytes. The runtime counts it as one copy.
  factory PolyGlueData.copyOf(Uint8List bytes) {
    final natives = _DataNatives.instance;
    final source = natives.storage(bytes.length).cast<Uint8>();

    try {
      source.asTypedList(bytes.length).setAll(0, bytes);
      return natives.create((owner) => natives.copy(source, bytes.length, owner));
    } finally {
      natives.free(source.cast());
    }
  }

  /// Takes over the owner token that native code wrote into the words of a call, such as a `DataRef` result, and clears those words, so native code releases only the owners Dart never took over. Generated code calls it.
  factory PolyGlueData.adopt(Pointer<Uint64> words, int offset) {
    final natives = _DataNatives.instance;

    return natives.create((owner) {
      final target = owner.cast<Uint64>();

      for (var index = 0; index < 4; ++index) {
        target[index] = words[offset + index];
        words[offset + index] = 0;
      }

      return 0;
    });
  }

  /// Borrows a view native code lent a Dart implementation for one call. The runtime ends the loan when the call returns, so a later use throws [PolyGlueStatus.staleHandle]. Generated code calls it.
  factory PolyGlueData.borrow(Pointer<Uint64> words, int offset) {
    final natives = _DataNatives.instance;
    final token = natives.storage(32).cast<Uint64>();

    for (var index = 0; index < 4; ++index) {
      token[index] = words[offset + index];
    }

    return PolyGlueData._(natives, token.cast(), true);
  }

  /// Retains a DataRef native code lent a Dart implementation, so the implementation may keep it after its call. Generated code calls it.
  factory PolyGlueData.retain(Pointer<Uint64> words, int offset) {
    final natives = _DataNatives.instance;
    return natives.create((owner) => natives.retain((words + offset).cast(), owner));
  }

  /// The copies the runtime has made since the process started, and their total size in bytes, in that order.
  static (int, int) copyCount() {
    final natives = _DataNatives.instance;
    final counts = natives.storage(16).cast<Uint64>();

    try {
      natives.copyCount(counts, counts + 1);
      return (counts[0], counts[1]);
    } finally {
      natives.free(counts.cast());
    }
  }

  final _DataNatives _natives;
  Pointer<PolyGlueToken> _handle;
  final bool _borrowed;

  /// The number of bytes.
  int get size {
    final handle = _borrow();
    final size = _natives.storage(8).cast<Uint64>();

    try {
      PolyGlueError.check(_natives.size(handle, size));
      return size.value;
    } finally {
      _natives.free(size.cast());
    }
  }

  /// A reference to a range of the same storage, so the bytes are not copied.
  PolyGlueData slice(int offset, int length) {
    final handle = _borrow();
    return _natives.create((slice) => _natives.slice(handle, offset, length, slice));
  }

  /// An explicit copy of the bytes into an independent list.
  Uint8List toBytes() {
    final handle = _borrow();
    final length = size;
    final target = _natives.storage(length).cast<Uint8>();

    try {
      PolyGlueError.check(_natives.read(handle, target, length));
      return Uint8List.fromList(target.asTypedList(length));
    } finally {
      _natives.free(target.cast());
    }
  }

  /// Copies [bytes] into the shared bytes at [offset]. Bytes past the end throw [PolyGlueStatus.invalidArgument], and bytes another owner also holds are read-only and throw [PolyGlueStatus.invalidState].
  void write(Uint8List bytes, [int offset = 0]) {
    final handle = _borrow();
    final source = _natives.storage(bytes.length).cast<Uint8>();

    try {
      source.asTypedList(bytes.length).setAll(0, bytes);
      PolyGlueError.check(_natives.write(handle, offset, source, bytes.length));
    } finally {
      _natives.free(source.cast());
    }
  }

  /// Releases this reference at once. A second call does nothing, and a later use throws [PolyGlueStatus.staleHandle]. The storage lives on while a slice or native code still refers to it.
  void release() {
    final handle = _handle;

    if (handle == nullptr) {
      return;
    }

    if (!_borrowed) {
      PolyGlueError.check(_natives.release(PolyGlue.releasing, handle));
    }

    _finalizer.detach(this);
    _natives.free(handle.cast());
    _handle = nullptr;
  }

  /// Takes the owner native code transferred to a caller, or retains the reference it lent a Dart implementation, as the exchange of the call decides. Generated code calls it for a DataRef inside another value.
  factory PolyGlueData.receive(PolyGlueExchange exchange, Pointer<Uint64> words, int offset) {
    return exchange.implementation ? PolyGlueData.retain(words, offset) : PolyGlueData.adopt(words, offset);
  }

  /// Lends this reference to native code for a call, which the exchange keeps it reachable for, or hands native code a new reference from a Dart implementation. Generated code calls it for a DataRef inside another value.
  void send(PolyGlueExchange exchange, Pointer<Uint64> words, int offset) {
    if (exchange.implementation) {
      final copy = _natives.create((owner) => _natives.retain(_borrow(), owner))..encode(words, offset);
      exchange.transfers.add(PolyGlueTransfer(copy._handOver, copy.release));
      return;
    }

    encode(words, offset);
    exchange.kept.add(this);
  }

  /// Copies the owner token into the words of a call. Generated code calls it while the call holds this reference, and native code retains the reference it keeps.
  void encode(Pointer<Uint64> words, int offset) {
    final handle = _borrow().cast<Uint64>();

    for (var index = 0; index < 4; ++index) {
      words[offset + index] = handle[index];
    }
  }

  // Gives up the reference without releasing it, because native code owns it now.
  void _handOver() {
    _finalizer.detach(this);
    _natives.free(_handle.cast());
    _handle = nullptr;
  }

  NativeFinalizer get _finalizer => _borrowed ? _natives.storageFinalizer : _natives.finalizer;

  Pointer<PolyGlueToken> _borrow() {
    final handle = _handle;

    if (handle == nullptr) {
      throw const PolyGlueError(PolyGlueStatus.staleHandle);
    }

    return handle;
  }
}
