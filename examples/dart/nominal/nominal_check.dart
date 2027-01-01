import 'package:household/household.dart';

import 'checking_configuration.dart';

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

Future<void> main() async {
  try {
    final sharing = Sharing.read | Sharing.remote;
    check(sharing.bits == 2147483649 && sharing == Sharing.all && sharing.hashCode == Sharing.all.hashCode, 'Flags preserve bit 31 and structural equality');
    check((sharing & Sharing.remote) == Sharing.remote && (sharing ^ Sharing.read) == Sharing.remote && ~Sharing.read == Sharing.remote, 'Flags operators keep the known bits');
    check(const Sharing(0) == Sharing.none && Availability.standard.rawValue == -2147483648, 'Raw values preserve empty flags and the signed minimum');

    ConfigurationFixture.setService();
    final configuration = ServiceRegistry.get(configurationService);
    final input = Envelope(Settings(Availability.standard, sharing));
    final returned = configuration.configure(input);
    check(returned == input && returned.hashCode == input.hashCode, 'Nested enums and flags survive a native round trip');
    check(configuration.select(Availability.standard, Sharing.none) == Availability.current, 'Empty flags survive a direct call');
    rejects(PolyGlueStatus.invalidArgument, () => configuration.select(Availability.standard, const Sharing(2)));
    rejects(PolyGlueStatus.invalidDescriptor, configuration.invalidResult);

    ServiceRegistry.set(configurationService, CheckingConfiguration());
    ConfigurationFixture.verify();
  } finally {
    await PolyGlue.close();
  }

  print('Dart enum and flags interop passed');
}
