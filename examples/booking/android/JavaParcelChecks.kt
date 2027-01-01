package polyglue.example

import app.booking.java.Booking
import app.booking.java.Cabin
import app.booking.java.Extras
import app.booking.java.Page
import app.booking.java.Passenger
import app.booking.java.Payment
import java.time.Duration
import java.time.Instant
import java.time.LocalDate
import java.time.LocalTime
import java.util.UUID

object JavaParcelChecks {
    fun verify(loader: ClassLoader) {
        val payments = listOf(Payment.Cash(), Payment.Card("4242"), Payment.Voucher(Passenger("Eva", 7)), Payment.Split(listOf(1L, Long.MIN_VALUE)))

        for (payment in payments) {
            check(ParcelTrip.travel(payment, loader) == payment)
            val booking = booking(payment, payments)
            check(ParcelTrip.travel(booking, loader) == booking)
        }
    }

    private fun booking(payment: Payment, history: List<Payment>): Booking = Booking(
        Long.MAX_VALUE,
        "",
        Passenger("Ana", 42),
        listOf(Passenger("Bia", null), Passenger("Caio", -1)),
        mapOf("Ana" to 12, "Bia" to 13),
        setOf("vip", "late"),
        listOf(listOf("LIS", "GRU"), emptyList()),
        doubleArrayOf(0.5, -0.0, Double.NaN),
        byteArrayOf(0, 1, -1),
        199.99,
        true,
        Cabin.BUSINESS,
        Extras.MEAL.or(Extras.PRIORITY),
        payment,
        if (payment == Payment.Cash()) null else payment,
        Instant.parse("1969-12-31T23:59:59.123456Z"),
        LocalDate.of(2024, 2, 29),
        if (payment == Payment.Cash()) null else LocalTime.of(23, 59, 59, 999_999_000),
        Duration.ofNanos(-1),
        UUID.fromString("00112233-4455-6677-8899-aabbccddeeff"),
        Page(history, history.size),
    )
}
