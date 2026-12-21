#include <cstdint>
#include <utility>
#include <variant>

#include "cpp-cart.hpp"

std::shared_ptr<app::shop::Cart> app::shop::Cart::create() {
    return wrap(std::make_shared<CppCart>());
}

app::shop::Basket app::shop::CppCart::add(Item item) {
    Basket basket;

    {
        const std::lock_guard lock(storedMutex);
        storedBasket.items.push_back(std::move(item));
        basket = storedBasket;
    }

    announce(basket);
    return basket;
}

std::vector<app::shop::Size> app::shop::CppCart::sizes() {
    return {Size::Small, Size::Large};
}

// A cash payment must cover one unit per item, and a refused payment names the size of the first item.
polyglue::Result<app::shop::Basket, app::shop::Size> app::shop::CppCart::pay(Payment payment) {
    Basket basket;

    {
        const std::lock_guard lock(storedMutex);
        const auto* cash = std::get_if<Payment::Cash>(&payment.value);

        if (cash != nullptr && cash->value < static_cast<std::int64_t>(storedBasket.items.size())) {
            return polyglue::Result<Basket, Size>::failure(storedBasket.items.empty() ? Size::Small : storedBasket.items.front().size);
        }

        storedBasket.paid = std::move(payment);
        basket = storedBasket;
    }

    announce(basket);
    return polyglue::Result<Basket, Size>::success(std::move(basket));
}

void app::shop::CppCart::watch(std::shared_ptr<CartListener> listener) {
    const std::lock_guard lock(storedMutex);
    storedListeners.push_back(std::move(listener));
}

// Checking out returns the largest item in the basket, or fails when the basket is empty.
void app::shop::CppCart::checkout(polyglue::Completion<Item> completion) {
    Basket basket;

    {
        const std::lock_guard lock(storedMutex);
        basket = storedBasket;
    }

    if (basket.items.empty()) {
        (void)completion.fail(polyglue::Status::InvalidState, "The basket is empty");
        return;
    }

    Item largest = basket.items.front();

    for (const auto& item : basket.items) {
        if (item.count > largest.count) {
            largest = item;
        }
    }

    (void)completion.complete(std::move(largest));
}

// Listeners run outside the lock, so a listener may call the cart again.
void app::shop::CppCart::announce(const Basket& basket) {
    std::vector<std::shared_ptr<CartListener>> listeners;

    {
        const std::lock_guard lock(storedMutex);
        listeners = storedListeners;
    }

    for (const auto& listener : listeners) {
        listener->changed(basket);
    }
}
