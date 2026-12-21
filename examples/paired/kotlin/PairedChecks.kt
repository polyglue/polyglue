package polyglue.example

import java.util.concurrent.atomic.AtomicInteger
import kotlinx.coroutines.runBlocking
import polyglue.example.shop.Basket
import polyglue.example.shop.Item
import polyglue.example.shop.Payment
import polyglue.example.shop.Size
import polyglue.example.shop.Storage
import polyglue.example.shop.kotlin.Cart
import polyglue.example.shop.kotlin.CartListener
import polyglue.support.kotlin.PolyGlueResult

// Java and Kotlin bindings of one module run in one app: Kotlin calls the C++ cart with the records, enums, flags and variants Java owns, and receives the same classes back.
object PairedChecks {
    fun verify() {
        val fromJava = JavaShopChecks.run()
        val cart = Cart.create()
        val changes = AtomicInteger()
        val listener = object : CartListener {
            override fun changed(basket: Basket) {
                changes.incrementAndGet()
            }
        }
        cart.watch(listener)

        val bread = Item("bread", 2, Size.SMALL, Storage.FRESH, null)
        val basket = cart.add(bread)
        check(basket.items() == listOf(bread) && basket.paid() == null)
        check(cart.add(fromJava).items() == listOf(bread, fromJava))
        check(cart.sizes() == listOf(Size.SMALL, Size.LARGE))

        val refused = cart.pay(Payment.Cash(1))
        check(refused is PolyGlueResult.Failure && refused.error == Size.SMALL)
        val paid = cart.pay(Payment.Cash(5))
        check(paid is PolyGlueResult.Success && paid.value.paid() == Payment.Cash(5))

        val largest = runBlocking { cart.checkout() }
        check(largest == fromJava && largest.storage() == Storage.FROZEN.or(Storage.FRESH))
        check(changes.get() == 3)
    }
}
