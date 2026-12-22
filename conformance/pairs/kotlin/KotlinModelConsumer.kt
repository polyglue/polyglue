package conformance.pairs.kotlin

import conformance.pairs.Buyer
import conformance.pairs.BuyerPage
import conformance.pairs.Level
import conformance.pairs.Order
import conformance.pairs.PairsConstants
import conformance.pairs.Payment
import polyglue.support.kotlin.PolyGlueResult
import java.util.Objects

/** Calls every operation of a model partner from Kotlin and records each passed case. The Kotlin partner computes the expected answers. */
internal class KotlinModelConsumer(private val partner: ModelPartner, provider: String) {
    private val recorder = KotlinRecorder(provider)
    private val rules = KotlinModelPartner()
    private val plain = plainOrder()
    private val full = fullOrder()
    private val repeated = repeatedOrder()

    fun verify() {
        verifyFields()
        verifyVariantsAndConstant()
        verifyOrders()
        verifyOptionalsAndResults()
    }

    private fun verifyFields() {
        run("collections.array.empty", plain.counts(), ModelPartner::nextCounts, ModelPartner::echoCounts)
        run("collections.array.large", full.counts(), ModelPartner::nextCounts, ModelPartner::echoCounts)
        run("collections.list.empty", plain.names(), ModelPartner::nextNames, ModelPartner::echoNames)
        run("collections.list.large", full.names(), ModelPartner::nextNames, ModelPartner::echoNames)
        run("collections.list.duplicates", repeated.names(), ModelPartner::nextNames, ModelPartner::echoNames)
        run("collections.list.nested", plain.rows(), ModelPartner::nextRows, ModelPartner::echoRows)
        run("collections.set.empty", plain.tags(), ModelPartner::nextTags, ModelPartner::echoTags)
        run("collections.set.duplicates", repeated.tags(), ModelPartner::nextTags, ModelPartner::echoTags)
        run("collections.map.empty", plain.prices(), ModelPartner::nextPrices, ModelPartner::echoPrices)
        run("collections.map.keys", repeated.prices(), ModelPartner::nextPrices, ModelPartner::echoPrices)
        run("collections.map.nested", plain.groups(), ModelPartner::nextGroups, ModelPartner::echoGroups)
        run("named-types.record.defaults", plain, ModelPartner::nextOrder, ModelPartner::echoOrder)
        run("named-types.record.nested", full, ModelPartner::nextOrder, ModelPartner::echoOrder)
        run("", repeated, ModelPartner::nextOrder, ModelPartner::echoOrder)
        run("", plain.page(), ModelPartner::nextPage, ModelPartner::echoPage)
        run("named-types.generic.instantiation", full.page(), ModelPartner::nextPage, ModelPartner::echoPage)
    }

    private fun verifyVariantsAndConstant() {
        run("named-types.variant.payload-free", Payment.Cash.INSTANCE, ModelPartner::nextPayment, ModelPartner::echoPayment)
        run("named-types.variant.payload", Payment.Card("paid"), ModelPartner::nextPayment, ModelPartner::echoPayment)
        run("", Payment.Card("blue"), ModelPartner::nextPayment, ModelPartner::echoPayment)
        recorder.require(partner.addLimit(1) == PairsConstants.LIMIT + 1, "named-types.constant.value", "input-output")
        recorder.require(partner.addLimit(-PairsConstants.LIMIT) == 0, "named-types.constant.value", "round-trip")
    }

    // The orders hold every collection and model as a field, and here they are the elements of a list.
    private fun verifyOrders() {
        val same = partner.reversedOrders(listOf(plain, full, repeated)) == listOf(repeated, full, plain)

        for (id in LIST_CASES + KEYED_CASES + MODEL_CASES) {
            recorder.require(same, id, "record-and-collection")
        }
    }

    private fun verifyOptionalsAndResults() {
        run("optional-result.optional.missing", null, ModelPartner::nextNote, ModelPartner::echoNote)
        run("", "", ModelPartner::nextNote, ModelPartner::echoNote)
        run("optional-result.optional.present", "found", ModelPartner::nextNote, ModelPartner::echoNote)
        run("optional-result.optional.nested", listOf(null, plain.buyer()), ModelPartner::nextBuyers, ModelPartner::echoBuyers)
        run("optional-result.result.success", PolyGlueResult.Success("fine"), ModelPartner::nextOutcome, ModelPartner::echoOutcome)
        run("", PolyGlueResult.Failure(Level.LOW), ModelPartner::nextOutcome, ModelPartner::echoOutcome)
        run("optional-result.result.error", PolyGlueResult.Failure(Level.HIGH), ModelPartner::nextOutcome, ModelPartner::echoOutcome)
        run("", PolyGlueResult.Failure("undone"), ModelPartner::nextDone, ModelPartner::echoDone)
        run("optional-result.result.void-success", PolyGlueResult.Success(Unit), ModelPartner::nextDone, ModelPartner::echoDone)
        run("", PolyGlueResult.Failure("closed"), ModelPartner::nextPages, ModelPartner::echoPages)
        run("optional-result.result.nested", PolyGlueResult.Success(full.page()), ModelPartner::nextPages, ModelPartner::echoPages)
    }

    private fun <T> run(id: String, value: T, next: ModelPartner.(T) -> T, echo: ModelPartner.(T) -> T) {
        recorder.require(Objects.deepEquals(partner.next(value), rules.next(value)), id, "input-output")
        recorder.require(Objects.deepEquals(partner.echo(value), value), id, "round-trip")
    }

    private fun plainOrder(): Order {
        val rows = listOf(listOf(1, 2), emptyList(), listOf(3))
        val groups = mapOf("first" to listOf(1, 2), "none" to emptyList())
        return Order(Buyer("Ana", Level.LOW), intArrayOf(), emptyList(), rows, emptySet(), emptyMap(), groups, Payment.Cash.INSTANCE, BuyerPage(emptyList(), 0))
    }

    private fun fullOrder(): Order {
        val order = plainOrder()
        val counts = IntArray(LARGE_COUNT) { it * -3 }
        val names = List(LARGE_COUNT) { "name $it" }
        val page = BuyerPage(listOf(order.buyer(), Buyer("", Level.HIGH)), 41)
        return Order(order.buyer(), counts, names, order.rows(), order.tags(), order.prices(), order.groups(), order.payment(), page)
    }

    private fun repeatedOrder(): Order {
        val order = plainOrder()
        val prices = mapOf("" to 1, "a b" to -2, "caf\u00e9" to 3)
        return Order(order.buyer(), order.counts(), listOf("a", "b", "a"), order.rows(), setOf("new", "old"), prices, order.groups(), Payment.Card("paid"), order.page(), 3, "", -PairsConstants.LIMIT)
    }

    private companion object {
        const val LARGE_COUNT = 5000
        val LIST_CASES = listOf("collections.array.empty", "collections.array.large", "collections.list.empty", "collections.list.large", "collections.list.duplicates", "collections.list.nested")
        val KEYED_CASES = listOf("collections.set.empty", "collections.set.duplicates", "collections.map.empty", "collections.map.keys", "collections.map.nested")
        val MODEL_CASES = listOf("named-types.record.nested", "named-types.record.defaults", "named-types.variant.payload", "named-types.variant.payload-free", "named-types.constant.value", "named-types.generic.instantiation")
    }
}
