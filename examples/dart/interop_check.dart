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
typedef _ServiceNative = Uint32 Function();
typedef _ServiceCall = int Function();
typedef _AttachedNative = Uint32 Function(Pointer<DartAttachment>);
typedef _AttachedCall = int Function(Pointer<DartAttachment>);
typedef _Retain = Pointer<PolyGlueToken> Function(Pointer<DartAttachment>, Pointer<PolyGlueToken>);

void check(bool condition, String message) {
  if (!condition) {
    throw StateError(message);
  }
}

void rejects(PolyGlueStatus status, void Function() operation) {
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

Future<void> waitFor(bool Function() condition, String message) async {
  final deadline = DateTime.now().add(const Duration(seconds: 10));

  while (!condition()) {
    if (DateTime.now().isAfter(deadline)) {
      throw StateError(message);
    }

    await Future<void>.delayed(const Duration(milliseconds: 1));
  }
}

// Dart and C++ take turns setting the probe service. Every caller reaches the latest one, and observers hear each change.
Future<void> verifyServices(DynamicLibrary library, CheckingProvider provider, BigInt signedMax, BigInt unsignedMax) async {
  final setNative = library.lookupFunction<_ServiceNative, _ServiceCall>('polyglue_fixture_service_set_native');
  final verifyFromNative = library.lookupFunction<_AttachedNative, _AttachedCall>('polyglue_fixture_service_verify');
  final foreignCall = library.lookupFunction<_ServiceNative, _ServiceCall>('polyglue_fixture_service_foreign_call');
  final bindings = NativeBindings.attach(library);
  final services = bindings.services;
  final context = bindings.openContext();
  final anchor = bindings.bindNative(context, nativeBind(library));
  var signals = 0;
  final subscription = services.observe<Probe>().listen((_) => signals++);
  await waitFor(() => signals == 1, 'Observing must emit once at the start');

  check(!services.contains<Probe>(), 'The probe slot starts empty');
  final probe = services.get<Probe>();
  rejects(PolyGlueStatus.missingService, probe.reset);

  services.set<Probe>(provider);
  await waitFor(() => signals == 2, 'Setting the service must signal observers');
  check(services.contains<Probe>(), 'The Dart probe fills the slot');
  probe.reset();
  check(provider.resets == 1, 'Dart reaches its own service through the slot');
  check(anchor.withNativeOwner((attachment, _) => verifyFromNative(attachment)) == 0, 'C++ reaches the Dart service while Dart calls into native code');
  check(provider.resets == 2, 'The C++ call must reach the Dart service');
  check(foreignCall() != 0 && provider.resets == 2, 'A foreign thread must never enter the Dart service');

  services.notify<Probe>();
  await waitFor(() => signals == 3, 'Notify must signal observers');

  check(setNative() == 0, 'C++ replaces the service');
  await waitFor(() => signals == 4, 'The C++ set must signal observers');
  check(probe.select(unsignedMax) == signedMax, 'Every caller reaches the latest implementation');

  services.set<Probe>(provider);
  await waitFor(() => signals == 5, 'The second Dart set must signal observers');
  await subscription.cancel();
  anchor.close();
  context.close();
  await services.close();
  await bindings.drainCallbacks().timeout(const Duration(seconds: 10));
  bindings.close();

  final observer = NativeBindings.attach(library);
  check(!observer.services.contains<Probe>(), 'Closing the Dart services clears the slots Dart set');
  await observer.services.close();
  observer.close();
}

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
  rejects(PolyGlueStatus.invalidOrigin, () => other.connectProbe(owner, (_) {}));
  rejects(PolyGlueStatus.invalidOrigin, () => other.bindNative(context, nativeBind(library)));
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

    rejects(PolyGlueStatus.providerFailed, () => proxy.echo(Sample(input.values, -1, false, 0, 0)));
    proxy.reset();
    return proxy;
  });
  rejects(PolyGlueStatus.staleHandle, escaped.reset);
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
  rejects(PolyGlueStatus.drainPending, context.close);
  rejects(PolyGlueStatus.drainPending, bindings.close);
  rejects(PolyGlueStatus.closedContext, () => bindings.bindProbe(context, provider));
  check(release(foreignTicket) == 0, 'The native worker must release the last ticket');
  await bindings.drainCallbacks().timeout(const Duration(seconds: 10));
  context.close();
  bindings.close();

  await verifyServices(library, CheckingProvider(signedMin, signedMax, unsignedMax, highBit), signedMax, unsignedMax);

  final workerValue = await runWorker(path);
  check(workerValue == signedMax, 'An independent Dart isolate must preserve exact 64-bit values');
  print('Dart native interop passed');
  print('Dart service slots passed');
}
