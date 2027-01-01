from collections.abc import Mapping, Sequence
from collections.abc import Set as AbstractSet

from pairs.buyer import Buyer
from pairs.buyer_page import BuyerPage
from pairs.constants import LIMIT
from pairs.level import Level
from pairs.model_partner import ModelPartner
from pairs.order import Order
from pairs.payment import Payment, PaymentCard, PaymentCash
from polyglue_support.failure import Failure
from polyglue_support.success import Success


# The partner that Python implements for collections, records, variants, optional values and results.
class PythonModelPartner(ModelPartner):
    def next_counts(self, value: Sequence[int]) -> Sequence[int]:
        return (*reversed(value), 9)

    def next_names(self, value: Sequence[str]) -> Sequence[str]:
        return (*reversed(value), "end")

    def next_rows(self, value: Sequence[Sequence[int]]) -> Sequence[Sequence[int]]:
        return (*reversed(value), (9,))

    def next_tags(self, value: AbstractSet[str]) -> AbstractSet[str]:
        return value | {"new"}

    def next_prices(self, value: Mapping[str, int]) -> Mapping[str, int]:
        return {name: price + 1 for name, price in value.items()}

    def next_groups(self, value: Mapping[str, Sequence[int]]) -> Mapping[str, Sequence[int]]:
        return {name: (*reversed(group), 9) for name, group in value.items()}

    def next_payment(self, value: Payment) -> Payment:
        match value:
            case PaymentCash():
                return PaymentCard("paid")
            case PaymentCard("paid"):
                return PaymentCash()
            case _:
                return value

    def next_page(self, value: BuyerPage) -> BuyerPage:
        return BuyerPage((*value.items, Buyer("last", Level.HIGH)), value.next + 1)

    def next_order(self, value: Order) -> Order:
        return Order(
            buyer=value.buyer,
            counts=self.next_counts(value.counts),
            names=self.next_names(value.names),
            rows=self.next_rows(value.rows),
            tags=self.next_tags(value.tags),
            prices=self.next_prices(value.prices),
            groups=self.next_groups(value.groups),
            payment=self.next_payment(value.payment),
            page=self.next_page(value.page),
        )

    def reversed_orders(self, value: Sequence[Order]) -> Sequence[Order]:
        return value[::-1]

    def add_limit(self, value: int) -> int:
        return value + LIMIT

    def next_note(self, value: str | None) -> str | None:
        match value:
            case None:
                return "found"
            case "found":
                return None
            case _:
                return value

    def next_buyers(self, value: Sequence[Buyer | None]) -> Sequence[Buyer | None]:
        return (*reversed(value), None)

    def next_outcome(self, value: Success[str] | Failure[Level]) -> Success[str] | Failure[Level]:
        match value:
            case Success("fine"):
                return Failure(Level.HIGH)
            case Failure(Level.HIGH):
                return Success("fine")
            case _:
                return value

    def next_done(self, value: Success[None] | Failure[str]) -> Success[None] | Failure[str]:
        match value:
            case Success():
                return Failure("undone")
            case Failure("undone"):
                return Success(None)
            case _:
                return value

    def next_pages(self, value: Success[BuyerPage] | Failure[str]) -> Success[BuyerPage] | Failure[str]:
        return Success(self.next_page(value.value)) if isinstance(value, Success) else value

    def echo_counts(self, value: Sequence[int]) -> Sequence[int]:
        return value

    def echo_names(self, value: Sequence[str]) -> Sequence[str]:
        return value

    def echo_rows(self, value: Sequence[Sequence[int]]) -> Sequence[Sequence[int]]:
        return value

    def echo_tags(self, value: AbstractSet[str]) -> AbstractSet[str]:
        return value

    def echo_prices(self, value: Mapping[str, int]) -> Mapping[str, int]:
        return value

    def echo_groups(self, value: Mapping[str, Sequence[int]]) -> Mapping[str, Sequence[int]]:
        return value

    def echo_payment(self, value: Payment) -> Payment:
        return value

    def echo_page(self, value: BuyerPage) -> BuyerPage:
        return value

    def echo_order(self, value: Order) -> Order:
        return value

    def echo_note(self, value: str | None) -> str | None:
        return value

    def echo_buyers(self, value: Sequence[Buyer | None]) -> Sequence[Buyer | None]:
        return value

    def echo_outcome(self, value: Success[str] | Failure[Level]) -> Success[str] | Failure[Level]:
        return value

    def echo_done(self, value: Success[None] | Failure[str]) -> Success[None] | Failure[str]:
        return value

    def echo_pages(self, value: Success[BuyerPage] | Failure[str]) -> Success[BuyerPage] | Failure[str]:
        return value
