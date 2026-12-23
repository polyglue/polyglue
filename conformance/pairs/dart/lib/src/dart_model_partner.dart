import 'dart:typed_data';

import 'package:conformance_pairs/conformance_pairs.dart';

/// The partner that Dart implements for collections, records, variants, optional values and results.
final class DartModelPartner implements ModelPartner {
  @override
  Int32List nextCounts(Int32List value) => Int32List.fromList([...value.reversed, 9]);

  @override
  List<String> nextNames(List<String> value) => [...value.reversed, 'end'];

  @override
  List<List<int>> nextRows(List<List<int>> value) => [
    ...value.reversed,
    [9],
  ];

  @override
  Set<String> nextTags(Set<String> value) => {...value, 'new'};

  @override
  Map<String, int> nextPrices(Map<String, int> value) => value.map((name, price) => MapEntry(name, price + 1));

  @override
  Map<String, List<int>> nextGroups(Map<String, List<int>> value) => value.map((name, group) => MapEntry(name, [...group.reversed, 9]));

  @override
  Payment nextPayment(Payment value) => switch (value) {
    PaymentCash() => const PaymentCard('paid'),
    PaymentCard(value: 'paid') => const PaymentCash(),
    PaymentCard() => value,
  };

  @override
  BuyerPage nextPage(BuyerPage value) => BuyerPage([...value.items, Buyer('last', Level.High)], value.next + 1);

  @override
  Order nextOrder(Order value) => Order(value.buyer, nextCounts(value.counts), nextNames(value.names), nextRows(value.rows), nextTags(value.tags), nextPrices(value.prices), nextGroups(value.groups), nextPayment(value.payment), nextPage(value.page));

  @override
  List<Order> reversedOrders(List<Order> value) => value.reversed.toList();

  @override
  int addLimit(int value) => value + limit;

  @override
  String? nextNote(String? value) => switch (value) {
    null => 'found',
    'found' => null,
    _ => value,
  };

  @override
  List<Buyer?> nextBuyers(List<Buyer?> value) => [...value.reversed, null];

  @override
  Result<String, Level> nextOutcome(Result<String, Level> value) {
    if (value == Result<String, Level>.success('fine')) {
      return Result.failure(Level.High);
    }

    return value == Result<String, Level>.failure(Level.High) ? Result.success('fine') : value;
  }

  @override
  VoidResult<String> nextDone(VoidResult<String> value) {
    if (value.isSuccess) {
      return VoidResult.failure('undone');
    }

    return value.error == 'undone' ? const VoidResult.success() : value;
  }

  @override
  Result<BuyerPage, String> nextPages(Result<BuyerPage, String> value) => value.isSuccess ? Result.success(nextPage(value.value)) : value;

  @override
  Int32List echoCounts(Int32List value) => value;

  @override
  List<String> echoNames(List<String> value) => value;

  @override
  List<List<int>> echoRows(List<List<int>> value) => value;

  @override
  Set<String> echoTags(Set<String> value) => value;

  @override
  Map<String, int> echoPrices(Map<String, int> value) => value;

  @override
  Map<String, List<int>> echoGroups(Map<String, List<int>> value) => value;

  @override
  Payment echoPayment(Payment value) => value;

  @override
  BuyerPage echoPage(BuyerPage value) => value;

  @override
  Order echoOrder(Order value) => value;

  @override
  String? echoNote(String? value) => value;

  @override
  List<Buyer?> echoBuyers(List<Buyer?> value) => value;

  @override
  Result<String, Level> echoOutcome(Result<String, Level> value) => value;

  @override
  VoidResult<String> echoDone(VoidResult<String> value) => value;

  @override
  Result<BuyerPage, String> echoPages(Result<BuyerPage, String> value) => value;
}
