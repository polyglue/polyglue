package polyglue.example

import polyglue.example.kitchen.Kitchen
import polyglue.example.kitchen.Portion
import polyglue.example.pantry.Diet
import polyglue.example.pantry.Item
import polyglue.example.pantry.Measure
import polyglue.example.pantry.Scale

// A Kotlin scale of the pantry module that C++ reaches through the kitchen module.
internal class KotlinScale : Scale {
    override fun weigh(item: Item): Int = item.grams * 3
}

internal object LinkedModulesChecks {
    // The kitchen module passes the record, enum, flags and interface of the pantry module in both directions, through the pantry module's own Kotlin package.
    fun verify() {
        Kitchen.create().use { kitchen ->
            val rice = Item("rice", 100)
            val bean = Item("bean", 7)
            val cooked = kitchen.cook(Portion(rice, Measure.Gram, Diet.Vegan, listOf(bean), null))

            check(cooked.item == Item("rice", 200))
            check(cooked.measure == Measure.Piece)
            check(cooked.diet == (Diet.Vegan or Diet.Gluten))
            check(cooked.extras == listOf(bean, Item("rice", 200)))
            check(cooked.spare == bean)

            check(kitchen.weigh(KotlinScale(), Item("salt", 5)) == 150)
            check(kitchen.swap(listOf(Measure.Gram, Measure.Piece, Measure.Gram)) == listOf(Measure.Piece, Measure.Gram, Measure.Piece))

            kitchen.scale().use { scale ->
                check(scale.weigh(Item("oil", 20)) == 23)
                check(kitchen.weigh(scale, Item("oil", 20)) == 230)
            }
        }
    }
}
