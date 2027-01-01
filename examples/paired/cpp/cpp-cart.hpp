#ifndef POLYGLUE_EXAMPLE_CPP_CART_HPP
#define POLYGLUE_EXAMPLE_CPP_CART_HPP

#include <memory>
#include <mutex>
#include <shop/Basket.hpp>
#include <shop/Cart.hpp>
#include <shop/CartListener.hpp>
#include <shop/Item.hpp>
#include <shop/Payment.hpp>
#include <shop/Size.hpp>
#include <vector>

namespace app::shop {

// A cart that keeps its basket in C++ and tells every listener about each change.
class CppCart final : public Cart {
   public:
    Basket add(Item item) override;
    std::vector<Size> sizes() override;
    polyglue::Result<Basket, Size> pay(Payment payment) override;
    void watch(std::shared_ptr<CartListener> listener) override;
    void checkout(polyglue::Completion<Item> completion) override;

   private:
    void announce(const Basket& basket);

    std::mutex storedMutex;
    Basket storedBasket;
    std::vector<std::shared_ptr<CartListener>> storedListeners;
};

}  // namespace app::shop

#endif
