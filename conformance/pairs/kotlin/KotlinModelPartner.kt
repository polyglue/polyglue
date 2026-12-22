package conformance.pairs.kotlin

import conformance.pairs.Buyer
import conformance.pairs.BuyerPage
import conformance.pairs.Level
import conformance.pairs.Order
import conformance.pairs.PairsConstants
import conformance.pairs.Payment
import polyglue.support.kotlin.PolyGlueResult

/** The partner that Kotlin implements for collections, records, variants, optional values and results. */
internal class KotlinModelPartner : ModelPartner {
    override fun nextCounts(value: IntArray): IntArray = value.reversedArray() + 9

    override fun nextNames(value: List<String>): List<String> = value.reversed() + "end"

    override fun nextRows(value: List<List<Int>>): List<List<Int>> = value.reversed() + listOf(listOf(9))

    override fun nextTags(value: Set<String>): Set<String> = value + "new"

    override fun nextPrices(value: Map<String, Int>): Map<String, Int> = value.mapValues { it.value + 1 }

    override fun nextGroups(value: Map<String, List<Int>>): Map<String, List<Int>> = value.mapValues { it.value.reversed() + 9 }

    override fun nextPayment(value: Payment): Payment = when (value) {
        Payment.Cash.INSTANCE -> Payment.Card("paid")
        Payment.Card("paid") -> Payment.Cash.INSTANCE
        else -> value
    }

    override fun nextPage(value: BuyerPage): BuyerPage = BuyerPage(value.items() + Buyer("last", Level.HIGH), value.next() + 1)

    override fun nextOrder(value: Order): Order = Order(value.buyer(), nextCounts(value.counts()), nextNames(value.names()), nextRows(value.rows()), nextTags(value.tags()), nextPrices(value.prices()), nextGroups(value.groups()), nextPayment(value.payment()), nextPage(value.page()))

    override fun reversedOrders(value: List<Order>): List<Order> = value.reversed()

    override fun addLimit(value: Int): Int = value + PairsConstants.LIMIT

    override fun nextNote(value: String?): String? = when (value) {
        null -> "found"
        "found" -> null
        else -> value
    }

    override fun nextBuyers(value: List<Buyer?>): List<Buyer?> = value.reversed() + null

    override fun nextOutcome(value: PolyGlueResult<String, Level>): PolyGlueResult<String, Level> = when (value) {
        PolyGlueResult.Success("fine") -> PolyGlueResult.Failure(Level.HIGH)
        PolyGlueResult.Failure(Level.HIGH) -> PolyGlueResult.Success("fine")
        else -> value
    }

    override fun nextDone(value: PolyGlueResult<Unit, String>): PolyGlueResult<Unit, String> = when (value) {
        PolyGlueResult.Success(Unit) -> PolyGlueResult.Failure("undone")
        PolyGlueResult.Failure("undone") -> PolyGlueResult.Success(Unit)
        else -> value
    }

    override fun nextPages(value: PolyGlueResult<BuyerPage, String>): PolyGlueResult<BuyerPage, String> = when (value) {
        is PolyGlueResult.Success -> PolyGlueResult.Success(nextPage(value.value))
        is PolyGlueResult.Failure -> value
    }

    override fun echoCounts(value: IntArray): IntArray = value

    override fun echoNames(value: List<String>): List<String> = value

    override fun echoRows(value: List<List<Int>>): List<List<Int>> = value

    override fun echoTags(value: Set<String>): Set<String> = value

    override fun echoPrices(value: Map<String, Int>): Map<String, Int> = value

    override fun echoGroups(value: Map<String, List<Int>>): Map<String, List<Int>> = value

    override fun echoPayment(value: Payment): Payment = value

    override fun echoPage(value: BuyerPage): BuyerPage = value

    override fun echoOrder(value: Order): Order = value

    override fun echoNote(value: String?): String? = value

    override fun echoBuyers(value: List<Buyer?>): List<Buyer?> = value

    override fun echoOutcome(value: PolyGlueResult<String, Level>): PolyGlueResult<String, Level> = value

    override fun echoDone(value: PolyGlueResult<Unit, String>): PolyGlueResult<Unit, String> = value

    override fun echoPages(value: PolyGlueResult<BuyerPage, String>): PolyGlueResult<BuyerPage, String> = value
}
