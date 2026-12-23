package polyglue.example

import kotlinx.coroutines.flow.Flow
import kotlinx.coroutines.flow.asFlow
import kotlinx.coroutines.flow.toList
import kotlinx.coroutines.runBlocking
import polyglue.example.kitchen.ColdLarder
import polyglue.example.kitchen.Kitchen
import polyglue.example.kitchen.OvenTimer
import polyglue.example.kitchen.Portion
import polyglue.example.kitchen.TallyDataRef
import polyglue.example.kitchen.TallyListPortion
import polyglue.example.kitchen.TallyOptionalPortion
import polyglue.example.kitchen.TallyPortion
import polyglue.example.kitchen.TallyScale
import polyglue.example.kitchen.TareScale
import polyglue.example.pantry.Diet
import polyglue.example.pantry.Item
import polyglue.example.pantry.Measure
import polyglue.example.pantry.Scale
import polyglue.example.pantry.Score
import polyglue.example.pantry.TallyInt32
import polyglue.example.pantry.clear
import polyglue.example.pantry.get
import polyglue.example.pantry.set
import polyglue.support.PolyGlueData
import polyglue.support.kotlin.PolyGlueResult
import polyglue.support.kotlin.ServiceRegistry

// A Kotlin scale of the pantry module that C++ reaches through the kitchen module.
internal class KotlinScale : Scale {
    override fun weigh(item: Item): Int = item.grams * 3
}

// A Kotlin tare scale of the kitchen module. It inherits the pantry scale, so it keeps its tare when it crosses as a scale.
internal class KotlinTareScale : TareScale {
    override fun weigh(item: Item): Int = item.grams - 3

    override fun tare(): Int = 3
}

// A Kotlin larder of the kitchen module. Every operation but the last one comes from the pantry module, with its containers and its stream.
internal class KotlinLarder(private val items: List<Item>) : ColdLarder {
    override fun stock(first: Item?): List<Item> = first?.let { listOf(it) } ?: items

    override fun named(items: Map<String, Item>): PolyGlueResult<List<Item>, String> = if (items.isEmpty()) PolyGlueResult.Failure("empty") else PolyGlueResult.Success(items.values.toList())

    override fun deliveries(): Flow<Item> = items.asFlow()

    override fun degrees(): Int = 4
}

internal object LinkedModulesChecks {
    // The kitchen module passes the record, enum, flags and interface of the pantry module in both directions, through the pantry module's own Kotlin package.
    fun verify() {
        val kitchen = Kitchen.create()
        val rice = Item("rice", 100)
        val bean = Item("bean", 7)
        val cooked = kitchen.cook(Portion(rice, Measure.GRAM, Diet.VEGAN, listOf(bean), null))

        check(cooked.item == Item("rice", 200))
        check(cooked.measure == Measure.PIECE)
        check(cooked.diet == (Diet.VEGAN or Diet.GLUTEN))
        check(cooked.extras == listOf(bean, Item("rice", 200)))
        check(cooked.spare == bean)

        check(kitchen.weigh(KotlinScale(), Item("salt", 5)) == 150)
        check(kitchen.swap(listOf(Measure.GRAM, Measure.PIECE, Measure.GRAM)) == listOf(Measure.PIECE, Measure.GRAM, Measure.PIECE))

        val scale = kitchen.scale()
        check(scale.weigh(Item("oil", 20)) == 23)
        check(kitchen.weigh(scale, Item("oil", 20)) == 230)

        // The pantry module owns the generic instance, and its specialize name is a typealias of the same class.
        val counted: Score = kitchen.visit(TallyInt32(80, 2))
        check(counted == TallyInt32(80, 3))

        // The kitchen module creates this instance from the pantry module's generic record.
        check(kitchen.recount(TallyPortion(cooked, 4)) == TallyPortion(cooked, 5))

        // Instances over a list and an optional of records carry the elements both ways.
        check(kitchen.latest(TallyListPortion(listOf(cooked), 2)) == TallyOptionalPortion(cooked, 2))
        check(kitchen.latest(TallyListPortion(emptyList(), 0)) == TallyOptionalPortion(null, 0))

        // An instance over an interface reference carries a Kotlin scale through C++.
        val relayed = kitchen.relay(TallyScale(KotlinScale(), 1))
        check(relayed.visits == 2 && relayed.value.weigh(Item("salt", 5)) == 15)

        // An instance over a DataRef carries Kotlin bytes through C++.
        val stamped = kitchen.stamp(TallyDataRef(PolyGlueData.copyOf(byteArrayOf(1, 2, 3)), 1))
        check(stamped.visits == 2 && stamped.value.toByteArray().contentEquals(byteArrayOf(1, 2, 3)))

        // A derived interface of the kitchen module inherits a pantry interface, and keeps its derived view when it crosses as the pantry base.
        val tareScale = kitchen.tareScale()
        check(tareScale.tare() == 7 && kitchen.tareOf(tareScale) == 7)
        check(kitchen.tareOf(KotlinTareScale()) == 3 && kitchen.tareOf(KotlinScale()) == -1)
        check(TareScale.cast(kitchen.reweigh(tareScale))?.tare() == 7 && TareScale.cast(kitchen.reweigh(KotlinScale())) == null)
        ServiceRegistry.set(Scale::class, KotlinTareScale())
        check(kitchen.tareOf(ServiceRegistry.get(Scale::class)) == 3)
        ServiceRegistry.clear(Scale::class)
        val timer = kitchen.timer()
        check(timer.seconds() == 90 && OvenTimer.cast(timer)?.degrees() == 220)

        // The operations a derived interface inherits carry the containers and the stream of the pantry module in both directions.
        val larder = kitchen.keep(KotlinLarder(listOf(rice, bean)))
        check(larder.degrees() == 4 && larder.stock(null) == listOf(rice, bean) && larder.stock(bean) == listOf(bean))
        check(larder.named(mapOf("a" to rice)) == PolyGlueResult.Success(listOf(rice)) && larder.named(emptyMap()) == PolyGlueResult.Failure("empty"))
        check(runBlocking { larder.deliveries().toList() } == listOf(rice, bean))
    }
}
