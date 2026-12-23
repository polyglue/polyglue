import 'dart:typed_data';

import 'package:conformance_pairs/conformance_pairs.dart';

import 'dart_model_equality.dart';
import 'dart_model_partner.dart';
import 'dart_recorder.dart';

/// Calls every operation of a model partner from Dart and records each passed case. The Dart partner computes the expected answers.
final class DartModelConsumer {
  DartModelConsumer(this.partner, String provider) : recorder = DartRecorder(provider);

  static const _largeCount = 5000;
  static const _listCases = ['collections.array.empty', 'collections.array.large', 'collections.list.empty', 'collections.list.large', 'collections.list.duplicates', 'collections.list.nested'];
  static const _keyedCases = ['collections.set.empty', 'collections.set.duplicates', 'collections.map.empty', 'collections.map.keys', 'collections.map.nested'];
  static const _modelCases = ['named-types.record.nested', 'named-types.record.defaults', 'named-types.variant.payload', 'named-types.variant.payload-free', 'named-types.constant.value', 'named-types.generic.instantiation'];

  final ModelPartner partner;
  final DartRecorder recorder;
  final _rules = DartModelPartner();
  final _plain = _plainOrder();
  final _full = _fullOrder();
  final _repeated = _repeatedOrder();

  void verify() {
    _verifyFields();
    _verifyVariantsAndConstant();
    _verifyOrders();
    _verifyOptionalsAndResults();
  }

  void _verifyFields() {
    _run('collections.array.empty', _plain.counts, partner.nextCounts, _rules.nextCounts, partner.echoCounts);
    _run('collections.array.large', _full.counts, partner.nextCounts, _rules.nextCounts, partner.echoCounts);
    _run('collections.list.empty', _plain.names, partner.nextNames, _rules.nextNames, partner.echoNames);
    _run('collections.list.large', _full.names, partner.nextNames, _rules.nextNames, partner.echoNames);
    _run('collections.list.duplicates', _repeated.names, partner.nextNames, _rules.nextNames, partner.echoNames);
    _run('collections.list.nested', _plain.rows, partner.nextRows, _rules.nextRows, partner.echoRows);
    _run('collections.set.empty', _plain.tags, partner.nextTags, _rules.nextTags, partner.echoTags);
    _run('collections.set.duplicates', _repeated.tags, partner.nextTags, _rules.nextTags, partner.echoTags);
    _run('collections.map.empty', _plain.prices, partner.nextPrices, _rules.nextPrices, partner.echoPrices);
    _run('collections.map.keys', _repeated.prices, partner.nextPrices, _rules.nextPrices, partner.echoPrices);
    _run('collections.map.nested', _plain.groups, partner.nextGroups, _rules.nextGroups, partner.echoGroups);
    _run('named-types.record.defaults', _plain, partner.nextOrder, _rules.nextOrder, partner.echoOrder);
    _run('named-types.record.nested', _full, partner.nextOrder, _rules.nextOrder, partner.echoOrder);
    _run('', _repeated, partner.nextOrder, _rules.nextOrder, partner.echoOrder);
    _run('', _plain.page, partner.nextPage, _rules.nextPage, partner.echoPage);
    _run('named-types.generic.instantiation', _full.page, partner.nextPage, _rules.nextPage, partner.echoPage);
  }

  void _verifyVariantsAndConstant() {
    _run<Payment>('named-types.variant.payload-free', const PaymentCash(), partner.nextPayment, _rules.nextPayment, partner.echoPayment);
    _run<Payment>('named-types.variant.payload', const PaymentCard('paid'), partner.nextPayment, _rules.nextPayment, partner.echoPayment);
    _run<Payment>('', const PaymentCard('blue'), partner.nextPayment, _rules.nextPayment, partner.echoPayment);
    recorder.require(partner.addLimit(1) == limit + 1, 'named-types.constant.value', 'input-output');
    recorder.require(partner.addLimit(-limit) == 0, 'named-types.constant.value', 'round-trip');
  }

  // The orders hold every collection and model as a field, and here they are the elements of a list.
  void _verifyOrders() {
    final same = DartModelEquality.same(partner.reversedOrders([_plain, _full, _repeated]), [_repeated, _full, _plain]);

    for (final id in [..._listCases, ..._keyedCases, ..._modelCases]) {
      recorder.require(same, id, 'record-and-collection');
    }
  }

  void _verifyOptionalsAndResults() {
    _run<String?>('optional-result.optional.missing', null, partner.nextNote, _rules.nextNote, partner.echoNote);
    _run<String?>('', '', partner.nextNote, _rules.nextNote, partner.echoNote);
    _run<String?>('optional-result.optional.present', 'found', partner.nextNote, _rules.nextNote, partner.echoNote);
    _run<List<Buyer?>>('optional-result.optional.nested', [null, _plain.buyer], partner.nextBuyers, _rules.nextBuyers, partner.echoBuyers);
    _run('optional-result.result.success', Result<String, Level>.success('fine'), partner.nextOutcome, _rules.nextOutcome, partner.echoOutcome);
    _run('', Result<String, Level>.failure(Level.Low), partner.nextOutcome, _rules.nextOutcome, partner.echoOutcome);
    _run('optional-result.result.error', Result<String, Level>.failure(Level.High), partner.nextOutcome, _rules.nextOutcome, partner.echoOutcome);
    _run('', VoidResult<String>.failure('undone'), partner.nextDone, _rules.nextDone, partner.echoDone);
    _run('optional-result.result.void-success', const VoidResult<String>.success(), partner.nextDone, _rules.nextDone, partner.echoDone);
    _run('', Result<BuyerPage, String>.failure('closed'), partner.nextPages, _rules.nextPages, partner.echoPages);
    _run('optional-result.result.nested', Result<BuyerPage, String>.success(_full.page), partner.nextPages, _rules.nextPages, partner.echoPages);
  }

  void _run<T>(String id, T value, T Function(T) next, T Function(T) rule, T Function(T) echo) {
    recorder.require(DartModelEquality.same(next(value), rule(value)), id, 'input-output');
    recorder.require(DartModelEquality.same(echo(value), value), id, 'round-trip');
  }

  static Order _plainOrder() {
    const rows = [
      [1, 2],
      <int>[],
      [3],
    ];
    const groups = {
      'first': [1, 2],
      'none': <int>[],
    };
    return Order(Buyer('Ana', Level.Low), Int32List(0), const [], rows, const {}, const {}, groups, const PaymentCash(), BuyerPage(const [], 0));
  }

  static Order _fullOrder() {
    final order = _plainOrder();
    final counts = Int32List.fromList([for (var index = 0; index < _largeCount; ++index) index * -3]);
    final names = [for (var index = 0; index < _largeCount; ++index) 'name $index'];
    final page = BuyerPage([order.buyer, Buyer('', Level.High)], 41);
    return Order(order.buyer, counts, names, order.rows, order.tags, order.prices, order.groups, order.payment, page);
  }

  static Order _repeatedOrder() {
    final order = _plainOrder();
    const prices = {'': 1, 'a b': -2, 'caf\u00e9': 3};
    return Order(order.buyer, order.counts, const ['a', 'b', 'a'], order.rows, const {'new', 'old'}, prices, order.groups, const PaymentCard('paid'), order.page, copies: 3, note: '', limit: -limit);
  }
}
