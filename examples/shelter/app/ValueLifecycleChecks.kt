package polyglue.example

import polyglue.example.shelter.Album
import polyglue.example.shelter.Search
import polyglue.example.shelter.Shelter
import polyglue.example.shelter.Voucher
import polyglue.support.kotlin.PolyGlueResult
import java.time.Duration
import java.time.Instant
import java.time.LocalDate

// Changes the containers and arrays a record, a variant case and a result were made from, which keep their own copy at any depth and compare it by content.
internal object ValueLifecycleChecks {
    fun verify() {
        val shelter = Shelter.create()
        val picture = byteArrayOf(1, 2)
        val pictures = mutableMapOf("rex" to picture)
        val album = Album(pictures, listOf(listOf(picture)), picture)
        val same = album()
        val found = Search.Pictures(pictures)
        val result = PolyGlueResult.Success(mapOf("rex" to listOf(picture)))
        check(album == same && album.hashCode() == same.hashCode()) { "Albums with equal pictures are equal" }
        check(shelter.file(album) == same) { "An album comes back equal to the one C++ received" }
        check(shelter.search(album) == found && found.hashCode() == Search.Pictures(same.pictures).hashCode()) { "The pictures a search found compare by content" }
        check(shelter.search(Album(emptyMap(), emptyList())) == Search.Nothing) { "A search through an empty album finds nothing" }

        picture[0] = 9
        pictures.clear()
        album.pictures.getValue("rex")[0] = 9
        album.sheets[0][0][0] = 9
        found.value.getValue("rex")[0] = 9
        result.value.getValue("rex")[0][0] = 9
        check(album == same && found == Search.Pictures(same.pictures) && result == PolyGlueResult.Success(mapOf("rex" to listOf(byteArrayOf(1, 2))))) { "Nothing outside a value changes what it holds" }

        val (_, sheets, cover) = album.copy(cover = null)
        check(sheets.size == 1 && cover == null && album.toString().contains("cover=[1, 2]")) { "A record with arrays offers what a data class does" }

        val defaults = Voucher("spring", LocalDate.of(2028, 2, 29), Instant.ofEpochSecond(-1, 999_999_000), Duration.ofMinutes(90), byteArrayOf(0, 127, -1), Instant.parse("9999-12-31T23:59:59.999999Z"), Duration.ofNanos(Long.MIN_VALUE), byteArrayOf(1, 2))
        check(Voucher("spring") == defaults) { "A voucher takes the exact defaults of its dates, times and bytes" }
    }

    private fun album(): Album = Album(mapOf("rex" to byteArrayOf(1, 2)), listOf(listOf(byteArrayOf(1, 2))), byteArrayOf(1, 2))
}
