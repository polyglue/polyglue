import 'dart:convert';
import 'dart:ffi';
import 'dart:io';
import 'dart:typed_data';

import 'package:vault/vault.dart';

typedef _VoidNative = Void Function();
typedef _VoidDart = void Function();
typedef _CountNative = Int64 Function();
typedef _CountDart = int Function();

const warmup = 2000;
const samples = 5000;

// Times one call at a time, so the median and tails describe a single crossing of the generated bridge, and counts the C++ allocations of the app binary per call.
Map<String, Object> measure(String name, void Function() call, _CountDart total) {
  for (var index = 0; index < warmup; ++index) {
    call();
  }

  final durations = List<int>.filled(samples, 0);
  final stopwatch = Stopwatch();
  final allocationsBefore = total();

  for (var index = 0; index < samples; ++index) {
    stopwatch
      ..reset()
      ..start();
    call();
    stopwatch.stop();
    durations[index] = stopwatch.elapsedTicks * 1000000000 ~/ stopwatch.frequency;
  }

  final allocations = (total() - allocationsBefore) / samples;
  durations.sort();
  final median = durations[samples ~/ 2];
  final p95 = durations[samples * 95 ~/ 100];
  final p99 = durations[samples * 99 ~/ 100];
  print('${name.padRight(36)} median ${median.toString().padLeft(8)}  p95 ${p95.toString().padLeft(8)}  p99 ${p99.toString().padLeft(8)}  allocations ${allocations.toStringAsFixed(2)}');
  return {'name': name, 'median': median, 'p95': p95, 'p99': p99, 'allocations': allocations};
}

// Records the latency of calls from Dart into the C++ vault through the generated Dart bridge, and of a C++ call back into Dart, as evidence without a threshold.
Future<void> main(List<String> arguments) async {
  if (arguments.length != 1) {
    throw ArgumentError('The benchmark needs an output path');
  }

  final library = PolyGlueNative.library;
  final install = library.lookupFunction<_VoidNative, _VoidDart>('vault_faults_install');
  final total = library.lookupFunction<_CountNative, _CountDart>('vault_faults_total');
  final clear = library.lookupFunction<_VoidNative, _VoidDart>('vault_faults_clear');

  install();
  final vault = ServiceRegistry.get(vaultService);
  final entry = Entry('rent', BigInt.from(1200), Kind.withdrawal, Uint8List.fromList([0, 255, 128]), ['home', 'monthly'], memo: 'paid');
  String audit(Entry audited) => audited.label;
  final cases = [
    measure('call with a scalar result', () => vault.withdraw(BigInt.from(40)), total),
    measure('call with text and a list of text', () => vault.labels('home '), total),
    measure('call with a record', () => vault.store(entry), total),
    measure('call back into Dart', () => vault.review(audit), total),
    measure('service slot lookup and call', () {
      final looked = ServiceRegistry.get(vaultService);
      looked.withdraw(BigInt.from(40));
      PolyGlue.release(looked);
    }, total),
    measure('take and release an interface reference', () => PolyGlue.release(vault.branch('north')), total),
  ];

  PolyGlue.release(vault);
  clear();
  await PolyGlue.close();
  final report = {'build': 'release', 'host': 'dart', 'runtime': 'Dart ${Platform.version.split(' ').first}', 'platform': '${Platform.operatingSystem}-${Abi.current()}', 'samples': samples, 'warmup': warmup, 'unit': 'ns per operation', 'cases': cases};
  File(arguments.single).writeAsStringSync('${jsonEncode(report)}\n');
  print('Generated Dart bridge benchmark recorded ${cases.length} cases');
}
