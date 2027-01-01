import 'package:conformance_pairs/conformance_pairs.dart';

import 'dart_buffer_consumer.dart';
import 'dart_buffer_partner.dart';
import 'dart_clerk.dart';
import 'dart_consumer.dart';
import 'dart_flow_consumer.dart';
import 'dart_flow_partner.dart';
import 'dart_model_consumer.dart';
import 'dart_model_partner.dart';
import 'dart_object_consumer.dart';
import 'dart_object_partner.dart';
import 'dart_partner.dart';
import 'dart_recorder.dart';
import 'dart_slot_consumer.dart';
import 'dart_slot_partner.dart';
import 'dart_stamp_consumer.dart';
import 'dart_stamp_partner.dart';
import 'dart_travel_consumer.dart';
import 'dart_travel_partner.dart';

/// One Dart host of the process or page, which joins the roster under its name.
final class DartHost {
  const DartHost(this.name);

  final String name;

  void join() {
    Roster.join(name, DartPartner());
    Roster.joinStamps(name, DartStampPartner());
    Roster.joinModels(name, DartModelPartner());
    Roster.joinObjects(name, DartObjectPartner());
    Roster.joinFlows(name, DartFlowPartner());
    Roster.joinBuffers(name, DartBufferPartner());
    Roster.joinSlots(name, DartSlotPartner(name));
    Roster.joinTravels(name, DartTravelPartner());
  }

  /// Calls every operation of the partner of another host.
  Future<void> verify(String provider) async {
    final recorder = DartRecorder(name, provider);
    DartConsumer(Roster.find(provider), recorder).verify();
    DartStampConsumer(Roster.findStamps(provider), recorder).verify();
    DartModelConsumer(Roster.findModels(provider), recorder).verify();
    DartObjectConsumer(Roster.findObjects(provider), recorder).verify();
    await DartFlowConsumer(Roster.findFlows(provider), recorder).verify();
    await DartBufferConsumer(Roster.findBuffers(provider), recorder).verify();
    DartSlotConsumer(Roster.findSlots(provider), recorder).verify();
    await DartTravelConsumer(Roster.findTravels(provider), recorder).verify();
  }

  /// Puts a clerk in its slot, which leaves it when the host closes.
  void attach() => ServiceRegistry.set(clerkService, DartClerk(name, 9));

  /// Calls the clerk of another host before it detaches, and returns the check that finds the slot empty after that.
  void Function() meet(String provider) => DartSlotConsumer.meet(DartRecorder(name, provider));
}
