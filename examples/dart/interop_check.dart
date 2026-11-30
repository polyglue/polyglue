import 'dart:ffi';
import 'dart:io';
import 'dart:isolate';

import 'package:polyglue_generated_arithmetic/polyglue.dart';

import 'checking_provider.dart';

typedef _BindNative = Uint32 Function(Pointer<PolyGlueToken>, Pointer<PolyGlueToken>);
typedef _Bind = int Function(Pointer<PolyGlueToken>, Pointer<PolyGlueToken>);
typedef _OwnerNative = Uint32 Function(Pointer<DartAttachment>, Pointer<PolyGlueToken>);
typedef _OwnerCall = int Function(Pointer<DartAttachment>, Pointer<PolyGlueToken>);
typedef _RetainNative = Pointer<PolyGlueToken> Function(Pointer<DartAttachment>, Pointer<PolyGlueToken>);
typedef _Retain = Pointer<PolyGlueToken> Function(Pointer<DartAttachment>, Pointer<PolyGlueToken>);

void check(bool condition, String message) {
  if (!condition) {
    throw StateError(message);
  }
}

void rejects(int status, void Function() operation) {
  try {
    operation();
  } on PolyGlueError catch (error) {
    check(error.status == status, 'Expected status $status, received ${error.status}');
    return;
  }

  throw StateError('Expected the call to fail with status $status');
}

_Bind nativeBind(DynamicLibrary library) => library.lookupFunction<_BindNative, _Bind>('polyglue_fixture_bind');

BigInt verifyWorker(String path) {
  final library = DynamicLibrary.open(path);
  final bindings = NativeBindings.attach(library);
  final context = bindings.openContext();
  final owner = bindings.bindNative(context, nativeBind(library));
  try {
    return bindings.connectProbe(owner, (proxy) => proxy.select((BigInt.one << 64) - BigInt.one));
  } finally {
    owner.close();
    context.close();
    bindings.close();
  }
}

Future<BigInt> runWorker(String path) => Isolate.run(() => verifyWorker(path));

Future<void> main(List<String> args) async {
  final path = File(args.single).resolveSymbolicLinksSync();
  final library = DynamicLibrary.open(path);
  final nativeVerify = library.lookupFunction<_OwnerNative, _OwnerCall>('polyglue_fixture_verify');
  final foreignCall = library.lookupFunction<_OwnerNative, _OwnerCall>('polyglue_fixture_foreign_call');
  final retain = library.lookupFunction<_RetainNative, _Retain>('polyglue_fixture_retain');
  final release = library.lookupFunction<Uint32 Function(Pointer<PolyGlueToken>), int Function(Pointer<PolyGlueToken>)>('polyglue_fixture_release_on_thread');
  final mismatch = library.lookupFunction<Uint32 Function(Uint64, Uint64, Uint64, Uint64), int Function(int, int, int, int)>('polyglue_dart_check_contract');

  check(mismatch(0, 0, 0, 0) == 6, 'A mismatched artifact contract must fail');
  final bindings = NativeBindings.attach(library);
  final other = NativeBindings.attach(library);
  final context = bindings.openContext();
  final owner = bindings.bindNative(context, nativeBind(library));
  rejects(3, () => other.connectProbe(owner, (_) {}));
  rejects(3, () => other.bindNative(context, nativeBind(library)));
  other.close();

  final highBit = BigInt.one << 63;
  final signedMin = -highBit;
  final signedMax = highBit - BigInt.one;
  final unsignedMax = (BigInt.one << 64) - BigInt.one;
  final input = Sample(Integers(signedMin, unsignedMax), 17, true, -0.0, double.infinity);
  final escaped = bindings.connectProbe(owner, (proxy) {
    check(proxy.echo(input) == input, 'The native return must preserve the nested record');
    check(proxy.select(unsignedMax) == signedMax, 'The native return must preserve the high bit');
    final echoed = proxy.echo(input);
    check(echoed.ratio == 0.0 && echoed.ratio.isNegative, 'The native return must preserve negative zero');
    final subnormal = proxy.echo(Sample(input.values, 17, false, 1.401298464324817e-45, -0.0));
    check(subnormal.ratio == 1.401298464324817e-45 && subnormal.precision == 0.0 && subnormal.precision.isNegative, 'The bridge preserves float32 subnormals and float64 signed zero');
    final rounded = proxy.echo(Sample(input.values, 17, false, 1.0000000596046448, double.nan));
    check(rounded.ratio == 1.0 && rounded.precision.isNaN, 'The float32 midpoint rounds to even and NaN survives');
    final expected = Sample(input.values, 17, false, 1.0, double.nan);
    check(rounded == expected && rounded.hashCode == expected.hashCode, 'Records compare and hash NaNs canonically');
    check(input != Sample(input.values, 17, true, 0.0, double.infinity), 'Record equality distinguishes signed zero');

    try {
      Sample(input.values, 17, true, 4e38, 0);
      throw StateError('Finite float32 overflow must fail');
    } on RangeError {
      // The finite input cannot be represented as float32.
    }

    rejects(13, () => proxy.echo(Sample(input.values, -1, false, 0, 0)));
    proxy.reset();
    return proxy;
  });
  rejects(4, escaped.reset);
  owner.close();

  final provider = CheckingProvider(signedMin, signedMax, unsignedMax, highBit);
  final dartOwner = bindings.bindProbe(context, provider);
  check(dartOwner.withNativeOwner(nativeVerify) == 0, 'C++ must invoke the Dart provider inline');
  check(provider.resets == 1, 'The inline void call must reach Dart');
  check(dartOwner.withNativeOwner(foreignCall) == 9, 'A foreign synchronous call must be rejected');
  check(provider.resets == 1, 'A foreign thread must never enter the Dart provider');

  final foreignTicket = dartOwner.withNativeOwner(retain);
  check(foreignTicket != nullptr, 'The native owner must retain an independent ticket');
  dartOwner.close();
  rejects(11, context.close);
  rejects(11, bindings.close);
  rejects(8, () => bindings.bindProbe(context, provider));
  check(release(foreignTicket) == 0, 'The native worker must release the last ticket');
  await bindings.drainCallbacks().timeout(const Duration(seconds: 10));
  context.close();
  bindings.close();

  final workerValue = await runWorker(path);
  check(workerValue == signedMax, 'An independent Dart isolate must preserve exact 64-bit values');
  print('Dart native interop passed');
}
