import 'package:conformance_pairs/conformance_pairs.dart';

import 'dart_clerk.dart';

/// The partner that Dart implements for the service slot of Clerk.
final class DartSlotPartner implements SlotPartner {
  @override
  void setClerk(int number) => ServiceRegistry.set<Clerk>(DartClerk(number));

  @override
  void clearClerk() => ServiceRegistry.clear<Clerk>();

  @override
  void notifyClerk() => ServiceRegistry.notify<Clerk>();
}
