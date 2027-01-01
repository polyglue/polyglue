import dataclasses
from collections.abc import Callable

from pairs.buyer import Buyer
from pairs.buyer_page import BuyerPage
from pairs.constants import LIMIT
from pairs.level import Level
from pairs.model_partner import ModelPartner
from pairs.order import Order
from pairs.payment import PaymentCard, PaymentCash
from polyglue_support.failure import Failure
from polyglue_support.success import Success
from python_model_partner import PythonModelPartner
from python_recorder import PythonRecorder

LARGE_COUNT = 5000
LIST_CASES = ("collections.array.empty", "collections.array.large", "collections.list.empty", "collections.list.large", "collections.list.duplicates", "collections.list.nested")
KEYED_CASES = ("collections.set.empty", "collections.set.duplicates", "collections.map.empty", "collections.map.keys", "collections.map.nested")
MODEL_CASES = ("named-types.record.nested", "named-types.record.defaults", "named-types.variant.payload", "named-types.variant.payload-free", "named-types.constant.value", "named-types.generic.instantiation")


# Calls every operation of a model partner from Python and records each passed case. The Python partner computes the expected answers.
class PythonModelConsumer:
    def __init__(self, partner: ModelPartner, provider: str) -> None:
        self.partner = partner
        self.rules = PythonModelPartner()
        self.recorder = PythonRecorder(provider)
        self.plain = PythonModelConsumer.plain_order()
        self.full = PythonModelConsumer.full_order(self.plain)
        self.repeated = PythonModelConsumer.repeated_order(self.plain)

    def verify(self) -> None:
        self.verify_fields()
        self.verify_variants_and_constant()
        self.verify_orders()
        self.verify_optionals_and_results()

    def verify_fields(self) -> None:
        self.run("collections.array.empty", self.plain.counts, ModelPartner.next_counts, ModelPartner.echo_counts)
        self.run("collections.array.large", self.full.counts, ModelPartner.next_counts, ModelPartner.echo_counts)
        self.run("collections.list.empty", self.plain.names, ModelPartner.next_names, ModelPartner.echo_names)
        self.run("collections.list.large", self.full.names, ModelPartner.next_names, ModelPartner.echo_names)
        self.run("collections.list.duplicates", self.repeated.names, ModelPartner.next_names, ModelPartner.echo_names)
        self.run("collections.list.nested", self.plain.rows, ModelPartner.next_rows, ModelPartner.echo_rows)
        self.run("collections.set.empty", self.plain.tags, ModelPartner.next_tags, ModelPartner.echo_tags)
        self.run("collections.set.duplicates", self.repeated.tags, ModelPartner.next_tags, ModelPartner.echo_tags)
        self.run("collections.map.empty", self.plain.prices, ModelPartner.next_prices, ModelPartner.echo_prices)
        self.run("collections.map.keys", self.repeated.prices, ModelPartner.next_prices, ModelPartner.echo_prices)
        self.run("collections.map.nested", self.plain.groups, ModelPartner.next_groups, ModelPartner.echo_groups)
        self.run("named-types.record.defaults", self.plain, ModelPartner.next_order, ModelPartner.echo_order)
        self.run("named-types.record.nested", self.full, ModelPartner.next_order, ModelPartner.echo_order)
        self.run("", self.repeated, ModelPartner.next_order, ModelPartner.echo_order)
        self.run("", self.plain.page, ModelPartner.next_page, ModelPartner.echo_page)
        self.run("named-types.generic.instantiation", self.full.page, ModelPartner.next_page, ModelPartner.echo_page)

    def verify_variants_and_constant(self) -> None:
        self.run("named-types.variant.payload-free", PaymentCash(), ModelPartner.next_payment, ModelPartner.echo_payment)
        self.run("named-types.variant.payload", PaymentCard("paid"), ModelPartner.next_payment, ModelPartner.echo_payment)
        self.run("", PaymentCard("blue"), ModelPartner.next_payment, ModelPartner.echo_payment)
        self.recorder.require(self.partner.add_limit(1) == LIMIT + 1, "named-types.constant.value", "input-output")
        self.recorder.require(self.partner.add_limit(-LIMIT) == 0, "named-types.constant.value", "round-trip")

    # The orders hold every collection and model as a field, and here they are the elements of a list.
    def verify_orders(self) -> None:
        same = self.partner.reversed_orders((self.plain, self.full, self.repeated)) == (self.repeated, self.full, self.plain)

        for case in LIST_CASES + KEYED_CASES + MODEL_CASES:
            self.recorder.require(same, case, "record-and-collection")

    def verify_optionals_and_results(self) -> None:
        self.run("optional-result.optional.missing", None, ModelPartner.next_note, ModelPartner.echo_note)
        self.run("", "", ModelPartner.next_note, ModelPartner.echo_note)
        self.run("optional-result.optional.present", "found", ModelPartner.next_note, ModelPartner.echo_note)
        self.run("optional-result.optional.nested", (None, self.plain.buyer), ModelPartner.next_buyers, ModelPartner.echo_buyers)
        self.run("optional-result.result.success", Success("fine"), ModelPartner.next_outcome, ModelPartner.echo_outcome)
        self.run("", Failure(Level.LOW), ModelPartner.next_outcome, ModelPartner.echo_outcome)
        self.run("optional-result.result.error", Failure(Level.HIGH), ModelPartner.next_outcome, ModelPartner.echo_outcome)
        self.run("", Failure("undone"), ModelPartner.next_done, ModelPartner.echo_done)
        self.run("optional-result.result.void-success", Success(None), ModelPartner.next_done, ModelPartner.echo_done)
        self.run("", Failure("closed"), ModelPartner.next_pages, ModelPartner.echo_pages)
        self.run("optional-result.result.nested", Success(self.full.page), ModelPartner.next_pages, ModelPartner.echo_pages)

    # The operation is named on the interface, and its name finds it on the partner and on the rules.
    def run[T](self, case: str, value: T, following: Callable[[ModelPartner, T], T], echo: Callable[[ModelPartner, T], T]) -> None:
        answer = getattr(self.partner, following.__name__)(value)
        self.recorder.require(answer == getattr(self.rules, following.__name__)(value), case, "input-output")
        self.recorder.require(getattr(self.partner, echo.__name__)(value) == value, case, "round-trip")

    @staticmethod
    def plain_order() -> Order:
        rows = ((1, 2), (), (3,))
        groups = {"first": (1, 2), "none": ()}
        return Order(buyer=Buyer("Ana", Level.LOW), counts=(), names=(), rows=rows, tags=frozenset(), prices={}, groups=groups, payment=PaymentCash(), page=BuyerPage((), 0))

    @staticmethod
    def full_order(order: Order) -> Order:
        counts = tuple(index * -3 for index in range(LARGE_COUNT))
        names = tuple(f"name {index}" for index in range(LARGE_COUNT))
        page = BuyerPage((order.buyer, Buyer("", Level.HIGH)), 41)
        return dataclasses.replace(order, counts=counts, names=names, page=page)

    @staticmethod
    def repeated_order(order: Order) -> Order:
        prices = {"": 1, "a b": -2, "caf\u00e9": 3}
        return dataclasses.replace(order, names=("a", "b", "a"), tags=frozenset(("new", "old")), prices=prices, payment=PaymentCard("paid"), copies=3, note="", limit=-LIMIT)
