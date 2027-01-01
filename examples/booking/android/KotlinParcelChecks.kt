package polyglue.example

import app.booking.Booking
import app.booking.Cabin
import app.booking.Extras
import app.booking.Page
import app.booking.Passenger
import app.booking.Payment
import java.time.Duration
import java.time.Instant
import java.time.LocalDate
import java.time.LocalTime
import java.util.UUID
import polyglue.support.PolyGlueRuntimeError
import polyglue.support.PolyGlueStatus

object KotlinParcelChecks {
    fun verify(loader: ClassLoader) {
        val payments = listOf(Payment.Cash, Payment.Card("4242"), Payment.Voucher(Passenger("Eva", 7)), Payment.Split(listOf(1, Long.MIN_VALUE)))

        for (payment in payments) {
            check(ParcelTrip.travel(payment, loader) == payment)
            val booking = booking(payment, payments)
            check(ParcelTrip.travel(booking, loader) == booking)
        }

        val passenger = Passenger("Zoë \u0000 🎉", null)
        check(ParcelTrip.travel(passenger, loader) == passenger)

        // Half of a surrogate pair has no UTF-8 form, so the value fails when Android stores it and never arrives changed.
        val failure = runCatching { ParcelTrip.travel(Passenger("a\ud800"), loader) }.exceptionOrNull()
        check(failure is PolyGlueRuntimeError && failure.status == PolyGlueStatus.InvalidArgument)
    }

    private fun booking(payment: Payment, history: List<Payment>): Booking = Booking(
        id = Long.MAX_VALUE,
        code = "",
        lead = Passenger("Ana", 42),
        others = listOf(Passenger("Bia"), Passenger("Caio", -1)),
        seats = mapOf("Ana" to 12, "Bia" to 13),
        tags = setOf("vip", "late"),
        legs = listOf(listOf("LIS", "GRU"), emptyList()),
        miles = doubleArrayOf(0.5, -0.0, Double.NaN),
        ticket = byteArrayOf(0, 1, -1),
        price = 199.99,
        refundable = true,
        cabin = Cabin.BUSINESS,
        extras = Extras.MEAL or Extras.PRIORITY,
        payment = payment,
        refund = if (payment == Payment.Cash) null else payment,
        bookedAt = Instant.parse("1969-12-31T23:59:59.123456Z"),
        day = LocalDate.of(2024, 2, 29),
        boarding = if (payment == Payment.Cash) null else LocalTime.of(23, 59, 59, 999_999_000),
        flight = Duration.ofNanos(-1),
        reference = UUID.fromString("00112233-4455-6677-8899-aabbccddeeff"),
        history = Page(history, history.size),
    )
}
