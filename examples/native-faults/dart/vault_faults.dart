import 'dart:ffi';
import 'dart:typed_data';

import 'package:vault/vault.dart';

typedef _VoidNative = Void Function();
typedef _VoidDart = void Function();
typedef _ArmNative = Void Function(Int64);
typedef _ArmDart = void Function(int);
typedef _DisarmNative = Int32 Function();
typedef _DisarmDart = int Function();
typedef _LiveNative = Int64 Function();
typedef _LiveDart = int Function();

String currentScenario = '';
int currentPoint = -1;

void check(bool condition, String what) {
  if (!condition) {
    throw StateError('$currentScenario: allocation point $currentPoint failed the check: $what');
  }
}

Entry entry() => Entry('rent', BigInt.from(1200), Kind.withdrawal, Uint8List.fromList([0, 255, 128]), ['home', 'monthly'], memo: '\u00e9 paid');

final scenarios = <(String, void Function(Vault))>[
  (
    'store a record',
    (vault) {
      final stored = vault.store(entry());
      check(stored.label == 'main: rent', 'the stored label');
      check(stored.receipt.join(',') == '0,255,128', 'the stored receipt');
      check(stored.tags.join(',') == 'home,monthly,kept', 'the stored tags');
      check(stored.memo == '\u00e9 paid', 'the stored memo');
    },
  ),
  ('list labels', (vault) => check(vault.labels('home ').join(',') == 'home rent,home food', 'the labels')),
  (
    'sum a list of records',
    (vault) {
      final sums = vault.totals([entry(), entry(), Entry('food', BigInt.from(300), Kind.withdrawal, Uint8List(0), [])]);
      check(sums.length == 2 && sums['rent'] == BigInt.from(2400) && sums['food'] == BigInt.from(300), 'the totals');
    },
  ),
  (
    'find an optional record',
    (vault) {
      final found = vault.find('rent');
      check(found != null && found.memo == 'monthly', 'the found entry');
      check(vault.find(null) == null, 'the missing entry');
    },
  ),
  (
    'return a business result',
    (vault) {
      final allowed = vault.withdraw(BigInt.from(40));
      check(allowed.isSuccess && allowed.value == BigInt.from(60), 'the allowed withdrawal');
      final refused = vault.withdraw(BigInt.from(400));
      check(!refused.isSuccess && refused.error == Refusal.overdrawn, 'the refused withdrawal');
    },
  ),
  ('call back the caller', (vault) => check(vault.review((audited) => 'audited ${audited.label} ${audited.tags.length}') == 'audited coffee 2', 'the audit line')),
  (
    'return an interface',
    (vault) {
      final branch = vault.branch('north');

      try {
        check(branch.labels('').join(',') == 'rent,food', 'the branch labels');
        check(branch.store(entry()).label == 'main/north: rent', 'the branch label');
      } finally {
        branch.release();
      }
    },
  ),
];

// Fails every C++ allocation of the app binary in turn, from the Dart proxy through the generated Dart glue into the C++ vault and back into a Dart callback. Each call must either return the exact result or throw a typed PolyGlueError, and must leave no allocation behind.
int sweep(Vault vault, String name, void Function(Vault) call, _ArmDart arm, _DisarmDart disarm, _LiveDart live) {
  currentScenario = name;

  // A first call creates what the runtime keeps for the process, so the sweep starts from a settled baseline.
  currentPoint = -1;
  call(vault);

  for (var point = 0; ; ++point) {
    currentPoint = point;
    final baseline = live();
    var completed = false;
    arm(point);

    try {
      call(vault);
      completed = true;
    } on PolyGlueError catch (error) {
      check(error.status == PolyGlueStatus.resourceExhausted || error.status == PolyGlueStatus.providerFailed, 'the error status ${error.status}');
    }

    final fired = disarm() != 0;
    check(live() == baseline, 'the live allocations, ${live() - baseline} left');

    if (!fired) {
      check(completed, 'the call without an injected failure');
      return point;
    }
  }
}

Future<void> main() async {
  final library = PolyGlue.library;
  final install = library.lookupFunction<_VoidNative, _VoidDart>('vault_faults_install');
  final arm = library.lookupFunction<_ArmNative, _ArmDart>('vault_faults_arm');
  final disarm = library.lookupFunction<_DisarmNative, _DisarmDart>('vault_faults_disarm');
  final live = library.lookupFunction<_LiveNative, _LiveDart>('vault_faults_live');
  final clear = library.lookupFunction<_VoidNative, _VoidDart>('vault_faults_clear');

  install();
  final vault = ServiceRegistry.get<Vault>();
  var points = 0;

  for (final (name, call) in scenarios) {
    final reached = sweep(vault, name, call, arm, disarm, live);
    check(reached > 0, 'an allocation point');
    print('${name.padRight(26)} $reached allocation points');
    points += reached;
  }

  vault.release();
  clear();
  await PolyGlue.close();
  print('Generated Dart glue fault sweep passed: ${scenarios.length} calls, $points injected failures');
}
