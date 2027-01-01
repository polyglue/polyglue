package polyglue.example;

import java.util.List;
import java.util.concurrent.atomic.AtomicInteger;
import polyglue.example.shop.Basket;
import polyglue.example.shop.Cart;
import polyglue.example.shop.CartListener;
import polyglue.example.shop.Item;
import polyglue.example.shop.Payment;
import polyglue.example.shop.Size;
import polyglue.example.shop.Storage;
import polyglue.support.PolyGlueResult;

// Java calls the C++ cart and implements its listener with the models it shares with Kotlin.
public final class JavaShopChecks {
    private JavaShopChecks() {}

    public static Item run() throws Exception {
        Cart cart = Cart.create();
        AtomicInteger changes = new AtomicInteger();
        CartListener listener = basket -> changes.incrementAndGet();
        cart.watch(listener);

        Item apples = new Item("apples", 3, Size.SMALL, Storage.FRESH, 2.5);
        Item ice = new Item("ice", 7, Size.LARGE, Storage.FROZEN.or(Storage.FRESH), null);
        Basket first = cart.add(apples);
        Basket second = cart.add(ice);
        check(first.items().equals(List.of(apples)) && second.items().equals(List.of(apples, ice)) && second.paid() == null);
        check(cart.sizes().equals(List.of(Size.SMALL, Size.LARGE)));

        PolyGlueResult<Basket, Size> refused = cart.pay(new Payment.Cash(1));
        check(refused instanceof PolyGlueResult.Failure<Basket, Size> failure && failure.error() == Size.SMALL);
        PolyGlueResult<Basket, Size> paid = cart.pay(new Payment.Card("visa"));
        check(paid instanceof PolyGlueResult.Success<Basket, Size> success && new Payment.Card("visa").equals(success.value().paid()));

        Item largest = cart.checkout().get();
        check(largest.equals(ice));
        check(changes.get() == 3);
        return ice;
    }

    private static void check(boolean condition) {
        if (!condition) {
            throw new IllegalStateException("Java shop check failed");
        }
    }
}
