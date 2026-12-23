import 'dart:isolate';

import 'package:conformance_pairs/conformance_pairs.dart';

import 'dart_buffer_consumer.dart';
import 'dart_buffer_partner.dart';
import 'dart_consumer.dart';
import 'dart_flow_consumer.dart';
import 'dart_flow_partner.dart';
import 'dart_model_consumer.dart';
import 'dart_model_partner.dart';
import 'dart_object_consumer.dart';
import 'dart_object_partner.dart';
import 'dart_partner.dart';
import 'dart_slot_consumer.dart';
import 'dart_slot_partner.dart';
import 'dart_stamp_consumer.dart';
import 'dart_stamp_partner.dart';
import 'dart_travel_consumer.dart';
import 'dart_travel_partner.dart';

/// Dart as one host of the process.
abstract final class DartHost {
  static void join() {
    Roster.join('dart', DartPartner());
    Roster.joinStamps('dart', DartStampPartner());
    Roster.joinModels('dart', DartModelPartner());
    Roster.joinObjects('dart', DartObjectPartner());
    Roster.joinFlows('dart', DartFlowPartner());
    Roster.joinBuffers('dart', DartBufferPartner());
    Roster.joinSlots('dart', DartSlotPartner());
    Roster.joinTravels('dart', DartTravelPartner());
  }

  /// Runs the consumers in an isolate of their own, which releases every object of the provider when it ends.
  static Future<void> verify(String provider) => Isolate.run(() => _verify(provider));

  static Future<void> _verify(String provider) async {
    DartConsumer(Roster.find(provider), provider).verify();
    DartStampConsumer(Roster.findStamps(provider), provider).verify();
    DartModelConsumer(Roster.findModels(provider), provider).verify();
    DartObjectConsumer(Roster.findObjects(provider), provider).verify();
    await DartFlowConsumer(Roster.findFlows(provider), provider).verify();
    await DartBufferConsumer(Roster.findBuffers(provider), provider).verify();
    await DartSlotConsumer(Roster.findSlots(provider), provider).verify();
    await DartTravelConsumer(Roster.findTravels(provider), provider).verify();
    await PolyGlue.close();
  }
}
