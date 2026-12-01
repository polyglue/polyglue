package polyglue.example

import polyglue.example.inventory.FieldValue
import polyglue.example.inventory.Inventory
import polyglue.example.inventory.InventoryBinding
import polyglue.example.inventory.Item
import polyglue.example.inventory.Kind
import polyglue.example.inventory.PolyGlueValue
import polyglue.example.inventory.Shelf
import polyglue.example.inventory.Visitor
import polyglue.example.inventory.polyglueRead_polyglue_inventory_set_int32
import polyglue.support.PolyGlueRuntimeError
import polyglue.support.PolyGlueStatus
import java.nio.ByteBuffer
import java.nio.ByteOrder

// The visitor names each group with its size and marks a group that holds the largest key.
internal class KotlinVisitor : Visitor {
    override fun visit(groups: Map<String, Set<ULong>>): Set<String> {
        val names = groups.map { (name, members) -> "$name:${members.size}" }.toMutableSet()

        if (groups.values.any { ULong.MAX_VALUE in it }) {
            names.add("max")
        }

        return names
    }
}

internal object InventoryChecks {
    // Kotlin passes and receives sets and maps with every key kind, nested sets in maps and optional sets, calls overloads and reuses support type names.
    fun verify() {
        Inventory.create().use { inventory ->
            check(inventory.tags(setOf(1, -2, Int.MIN_VALUE + 1)) == setOf(-1, 2, Int.MAX_VALUE))
            check(inventory.tags(emptySet()).isEmpty())
            check(inventory.kinds(setOf(Kind.Tool)) == setOf(Kind.Tool, Kind.Part))
            check(inventory.switches(setOf(true)) == setOf(false) && inventory.switches(setOf(true, false)) == setOf(true, false))
            check(inventory.stock(mapOf("bolt" to Item("bolt", 1))) == mapOf("bolt" to Item("bolt", 2), "spare" to Item("spare", 0)))

            val shelf = inventory.shelf(Shelf(setOf("top"), mapOf("box" to Item("?", 3)), setOf(Kind.Part)))
            check(shelf.labels == setOf("top", "checked") && shelf.stock == mapOf("box" to Item("box item", 3)) && shelf.kinds == setOf(Kind.Part, Kind.Tool))

            check(inventory.groups(mapOf("a" to setOf(5uL), "b" to emptySet())) == mapOf("a" to setOf(5uL, 1uL), "b" to setOf(0uL)))
            check(inventory.maybe(null) == setOf("empty") && inventory.maybe(emptySet()) == null)

            // A precomposed and a decomposed letter are distinct keys, because keys compare by Unicode scalars.
            val accents = setOf("é", "é")
            check(accents.size == 2 && inventory.maybe(accents) == accents)

            check(inventory.visit(KotlinVisitor()) == setOf("north:2", "south:0", "west:1", "max"))
            check(inventory.find(7) == "id 7" && inventory.find("box") == "name box")
            check(inventory.find(Kind.Tool, null) == "tool limit none" && inventory.find(Kind.Part, 3) == "part limit 3")
            check(inventory.names(FieldValue(1), PolyGlueValue(2), polyglue.example.inventory.ServiceRegistry(3), InventoryBinding("binding")) == "6 binding")

            val received = inventory.tags(setOf(4))
            val rejected = runCatching { (received as MutableSet<Int>).add(5) }.exceptionOrNull()
            check(rejected is UnsupportedOperationException)
        }

        verifyDuplicates()
    }

    // Native code that sends the same key twice is rejected, because a Kotlin set cannot hold both.
    private fun verifyDuplicates() {
        val packed = ByteBuffer.allocate(24).order(ByteOrder.LITTLE_ENDIAN).putLong(2L).putLong(5L).putLong(5L).array()
        val failure = runCatching { polyglueRead_polyglue_inventory_set_int32(packed) }.exceptionOrNull()
        check(failure is PolyGlueRuntimeError && failure.status == PolyGlueStatus.InvalidDescriptor)
    }
}
