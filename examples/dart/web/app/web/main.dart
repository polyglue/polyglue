import 'dart:js_interop';

import 'package:polyglue_dart_web_example/journal_checks.dart';
import 'package:journal/journal.dart';

import 'closed_callers.dart';

/// The page calls this after it replaced one of the services Dart set. It closes Dart and checks what a closed Dart refuses.
@JS('closeDart')
external set closeDart(JSFunction close);

/// The Dart layer of the page, which the page leaves in its slot.
final class DartPageOwner implements PageOwner {
  @override
  String owner() => 'Dart';
}

/// The page serves the generated JavaScript module with the app binary next to it. JavaScript loaded it first and set its clock, so this load returns the same instance.
Future<void> main() async {
  try {
    ServiceRegistry.contains<Clock>();
    throw StateError('A call before PolyGlue.load must fail');
  } on PolyGlueError catch (error) {
    check(error.status == PolyGlueStatus.notReady && error.toString().contains('module journal'), 'A call before load names its module');
  }

  await PolyGlue.load();

  try {
    await PolyGlue.load(wasm: Uri.parse('other.wasm'));
    throw StateError('Loading another binary must fail');
  } on PolyGlueError catch (error) {
    check(error.status == PolyGlueStatus.invalidState, 'Loading another binary fails with invalidState');
  }

  // The browser reports an uncaught Dart error without its message, so the page prints it first.
  try {
    final above = BigInt.two.pow(62) + BigInt.from(7);
    check(ServiceRegistry.get<Clock>().now() == above, 'Dart reads the JavaScript clock with an exact 64-bit value');
    await verifyWaitingStream();
    await verifyJournal();
    ServiceRegistry.set<PageOwner>(DartPageOwner());
    closeDart = (() => closeDartAndRefuse().toJS).toJS;
  } catch (error) {
    print('Dart Web journal failed: $error');
    rethrow;
  }

  print('Dart Web journal passed');
}
