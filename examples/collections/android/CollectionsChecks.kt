package polyglue.example

import polyglue.example.collections.Availability
import polyglue.example.collections.BIGGEST
import polyglue.example.collections.Catalog
import polyglue.example.collections.FLOOR
import polyglue.example.collections.HEADER
import polyglue.example.collections.Item
import polyglue.example.collections.LABELS
import polyglue.example.collections.LOWEST
import polyglue.example.collections.NEGATIVE_ZERO
import polyglue.example.collections.PREFERRED
import polyglue.example.collections.RETRIES
import polyglue.example.collections.Reader
import polyglue.example.collections.Relay
import polyglue.example.collections.SIGNATURE
import polyglue.example.collections.SILENCE
import polyglue.example.collections.STEPS
import polyglue.example.collections.Sharing
import polyglue.example.collections.Shelf
import polyglue.example.collections.Sorter
import polyglue.support.PolyGlueRuntimeError

// The sorter orders the records C++ hands it by name.
internal class KotlinSorter : Sorter {
    override fun sort(items: List<Item>): List<Item> = items.sortedBy { it.name }
}

// The relay hands the C++ readers it receives back to C++ in reverse order.
internal class KotlinRelay : Relay {
    override fun pass(readers: List<Reader>): List<Reader> = readers.reversed()
}

internal object CollectionsChecks {
    // Kotlin passes and receives lists of enums, flags, records, optionals, inner lists and references, and reads every constant kind.
    fun verify() {
        check(LOWEST == Int.MIN_VALUE && BIGGEST == ULong.MAX_VALUE && NEGATIVE_ZERO.toRawBits() == Long.MIN_VALUE && PREFERRED == Availability.Busy)
        check(LABELS == listOf("north", "south") && STEPS.contentEquals(shortArrayOf(Short.MIN_VALUE, 7)))
        STEPS[0] = 1
        check(STEPS[0] == Short.MIN_VALUE)
        check(SIGNATURE.contentEquals(byteArrayOf(80, 0, -1)) && HEADER?.contentEquals(byteArrayOf(0, -1)) == true)
        SIGNATURE[0] = 0
        check(SIGNATURE[0] == 80.toByte())
        check(RETRIES == 3 && SILENCE == null && FLOOR == Long.MIN_VALUE)

        val catalog = Catalog.create()
        check(catalog.availabilities(listOf(Availability.Ready, Availability.Busy, Availability.Busy)) == listOf(Availability.Busy, Availability.Busy, Availability.Ready))
        check(catalog.sharing(listOf(Sharing.Write, Sharing.Read)).map { it.rawValue } == listOf(3u, 1u))
        check(catalog.availabilities(emptyList()).isEmpty())

        val items = listOf(Item("pear", listOf(Availability.Busy), 2.5), Item("apple", emptyList(), null))
        val shelf = catalog.shelf("fruit", items)
        check(shelf == Shelf("fruit", items, listOf(2, null, -2), listOf(listOf(1), emptyList(), listOf(2, 3)), listOf(Sharing.Read, Sharing.Write)))
        check(catalog.count(shelf) == 2 + 1 + 1 + 0 + 3 + 2)

        val sorted = catalog.sortWith(KotlinSorter(), items)
        check(sorted.map { it.name } == listOf("apple", "pear") && sorted[1].weight == 2.5)

        val readers = catalog.readers(3)
        check(readers.map { it.name() } == listOf("reader 0", "reader 1", "reader 2"))
        check(catalog.names(readers.reversed()) == listOf("reader 2", "reader 1", "reader 0"))

        check(catalog.relay(KotlinRelay(), 2) == listOf("reader 1", "reader 0"))

        check(runCatching { catalog.undeclared() }.exceptionOrNull() is PolyGlueRuntimeError)
    }
}
