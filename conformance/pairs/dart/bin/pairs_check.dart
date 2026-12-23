import 'package:conformance_pairs/conformance_pairs.dart';
import 'package:pairs_host/src/pairs_run.dart';

/// Runs every ordered pair and writes the passed cases to the file named by the argument.
Future<void> main(List<String> arguments) async {
  await PairsRun.verify();
  Roster.save(arguments.single);
  await PolyGlue.close();
  print('Ordered pairs of ${PairsRun.hosts.join(', ')} passed');
}
