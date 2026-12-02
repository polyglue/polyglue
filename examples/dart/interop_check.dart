import 'dart:ffi';
import 'dart:isolate';

import 'package:arithmetic/arithmetic.dart';

import 'checking_provider.dart';

typedef _ServiceNative = Uint32 Function();
typedef _ServiceCall = int Function();
typedef _AttachedNative = Uint32 Function(Pointer<DartAttachment>);
typedef _AttachedCall = int Function(Pointer<DartAttachment>);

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

// A new isolate attaches to the app binary on its own first call. The main isolate closed, which cleared the slot it set.
Future<BigInt> verifyWorker() async {
  final setNative = PolyGlue.library.lookupFunction<_ServiceNative, _ServiceCall>('polyglue_fixture_service_set_native');
  check(!ServiceRegistry.contains<Probe>(), 'Closing PolyGlue clears the slots Dart set');
  check(setNative() == 0, 'C++ sets the probe for the worker isolate');

  try {
    return ServiceRegistry.get<Probe>().select((BigInt.one << 64) - BigInt.one);
  } finally {
    await PolyGlue.close();
  }
}

Future<BigInt> runWorker() => Isolate.run(verifyWorker);

Future<void> waitFor(bool Function() condition, String message) async {
  final deadline = DateTime.now().add(const Duration(seconds: 10));

  while (!condition()) {
    if (DateTime.now().isAfter(deadline)) {
      throw StateError(message);
    }

    await Future<void>.delayed(const Duration(milliseconds: 1));
  }
}

// C++ sets the probe service, and Dart checks every value conversion through it.
void verifyNativeProbe(Probe proxy, BigInt signedMin, BigInt signedMax, BigInt unsignedMax) {
  final input = Sample(Integers(signedMin, unsignedMax), 17, true, -0.0, double.infinity);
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
}

// Dart and C++ take turns setting the probe service. Every caller reaches the latest one, and observers hear each change.
Future<void> main() async {
  await PolyGlue.load();
  final library = PolyGlue.library;
  final setNative = library.lookupFunction<_ServiceNative, _ServiceCall>('polyglue_fixture_service_set_native');
  final verifyFromNative = library.lookupFunction<_AttachedNative, _AttachedCall>('polyglue_fixture_service_verify');
  final foreignCall = library.lookupFunction<_ServiceNative, _ServiceCall>('polyglue_fixture_service_foreign_call');
  final mismatch = library.lookupFunction<Uint32 Function(Uint64, Uint64, Uint64, Uint64), int Function(int, int, int, int)>('polyglue_dart_check_contract_arithmetic');
  check(mismatch(0, 0, 0, 0) == 6, 'A mismatched artifact contract must fail');

  final highBit = BigInt.one << 63;
  final signedMin = -highBit;
  final signedMax = highBit - BigInt.one;
  final unsignedMax = (BigInt.one << 64) - BigInt.one;
  final provider = CheckingProvider(signedMin, signedMax, unsignedMax, highBit);
  var signals = 0;
  final subscription = ServiceRegistry.observe<Probe>().listen((_) => signals++);
  await waitFor(() => signals == 1, 'Observing must emit once at the start');

  check(!ServiceRegistry.contains<Probe>(), 'The probe slot starts empty');
  final probe = ServiceRegistry.get<Probe>();
  rejects(PolyGlueStatus.missingService, probe.reset);

  check(setNative() == 0, 'C++ sets the service');
  await waitFor(() => signals == 2, 'The C++ set must signal observers');
  verifyNativeProbe(probe, signedMin, signedMax, unsignedMax);

  ServiceRegistry.set<Probe>(provider);
  await waitFor(() => signals == 3, 'Setting the service must signal observers');
  check(ServiceRegistry.contains<Probe>(), 'The Dart probe fills the slot');
  probe.reset();
  check(provider.resets == 1, 'Dart reaches its own service through the slot');
  check(verifyFromNative(PolyGlue.attachment) == 0, 'C++ reaches the Dart service while Dart calls into native code');
  check(provider.resets == 2, 'The C++ call must reach the Dart service');
  check(foreignCall() != 0 && provider.resets == 2, 'A foreign thread must never enter the Dart service');

  ServiceRegistry.notify<Probe>();
  await waitFor(() => signals == 4, 'Notify must signal observers');

  check(setNative() == 0, 'C++ replaces the service');
  await waitFor(() => signals == 5, 'The second C++ set must signal observers');
  check(probe.select(unsignedMax) == signedMax, 'Every caller reaches the latest implementation');

  ServiceRegistry.set<Probe>(provider);
  await waitFor(() => signals == 6, 'The second Dart set must signal observers');
  await subscription.cancel();
  await PolyGlue.close().timeout(const Duration(seconds: 10));
  rejects(PolyGlueStatus.closedContext, probe.reset);
  rejects(PolyGlueStatus.closedContext, () => ServiceRegistry.contains<Probe>());

  final workerValue = await runWorker();
  check(workerValue == signedMax, 'An independent Dart isolate must preserve exact 64-bit values');
  print('Dart native interop passed');
  print('Dart service slots passed');
}
