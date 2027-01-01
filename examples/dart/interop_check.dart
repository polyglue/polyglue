import 'dart:ffi';
import 'dart:isolate';

import 'package:arithmetic/arithmetic.dart';

import 'checking_provider.dart';

typedef _ServiceNative = Uint32 Function();
typedef _ServiceCall = int Function();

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
  check(!ServiceRegistry.contains(probeService), 'Closing PolyGlue clears the slots Dart set');
  ArithmeticFixture.setNative();

  try {
    return ServiceRegistry.get(probeService).select((BigInt.one << 64) - BigInt.one);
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
    proxy.echo(Sample(input.values, 17, true, 4e38, 0));
    throw StateError('Finite float32 overflow must fail');
  } on RangeError {
    // The finite input cannot be represented as float32.
  }

  rejects(PolyGlueStatus.providerFailed, () => proxy.echo(Sample(input.values, -1, false, 0, 0)));
  proxy.reset();
}

// Dart and C++ take turns setting the probe service. Every caller reaches the latest one.
Future<void> main() async {
  await PolyGlue.load();
  final library = PolyGlueNative.library;
  final foreignStart = library.lookupFunction<_ServiceNative, _ServiceCall>('polyglue_fixture_service_foreign_start');
  final foreignFinish = library.lookupFunction<_ServiceNative, _ServiceCall>('polyglue_fixture_service_foreign_finish');
  final compare = library.lookupFunction<Uint32 Function(Pointer<Uint8>), int Function(Pointer<Uint8>)>('arithmetic_wire_contract');
  final digest = library.lookupFunction<Pointer<Uint8> Function(Size), Pointer<Uint8> Function(int)>('polyglue_dart_allocate')(32);
  digest.asTypedList(32).fillRange(0, 32, 0);
  check(compare(digest) == PolyGlueStatus.incompatibleContract.code, 'A mismatched artifact contract must fail');
  library.lookupFunction<Void Function(Pointer<Uint8>), void Function(Pointer<Uint8>)>('polyglue_dart_free')(digest);

  final highBit = BigInt.one << 63;
  final signedMin = -highBit;
  final signedMax = highBit - BigInt.one;
  final unsignedMax = (BigInt.one << 64) - BigInt.one;
  final provider = CheckingProvider(signedMin, signedMax, unsignedMax, highBit);

  check(!ServiceRegistry.contains(probeService), 'The probe slot starts empty');
  final probe = ServiceRegistry.get(probeService);
  rejects(PolyGlueStatus.missingService, probe.reset);

  ArithmeticFixture.setNative();
  verifyNativeProbe(probe, signedMin, signedMax, unsignedMax);

  ServiceRegistry.set(probeService, provider);
  check(ServiceRegistry.contains(probeService), 'The Dart probe fills the slot');
  probe.reset();
  check(provider.resets == 1, 'Dart reaches its own service through the slot');
  ArithmeticFixture.verify();
  check(provider.resets == 2, 'The C++ call must reach the Dart service');
  check(foreignStart() == 0, 'A foreign thread starts calling the Dart service');
  await waitFor(() => provider.resets == 3, 'A foreign thread reaches the Dart service through the isolate');
  check(foreignFinish() == 0, 'A foreign thread receives the answer of the Dart service');

  ArithmeticFixture.setNative();
  check(probe.select(unsignedMax) == signedMax, 'Every caller reaches the latest implementation');

  ServiceRegistry.set(probeService, provider);
  await PolyGlue.close().timeout(const Duration(seconds: 10));
  rejects(PolyGlueStatus.closedContext, probe.reset);
  rejects(PolyGlueStatus.closedContext, () => ServiceRegistry.contains(probeService));

  final workerValue = await runWorker();
  check(workerValue == signedMax, 'An independent Dart isolate must preserve exact 64-bit values');
  print('Dart native interop passed');
  print('Dart service slots passed');
}
