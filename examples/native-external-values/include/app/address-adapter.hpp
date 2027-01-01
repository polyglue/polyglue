#ifndef APP_ADDRESS_ADAPTER_HPP
#define APP_ADDRESS_ADAPTER_HPP

#include <app/address.hpp>
#include <stdexcept>
#include <tour/AddressValue.hpp>

namespace app {

// Makes a new representation for each call, so the generated code must keep its text and list while the call reads them.
class AddressAdapter {
   public:
    static tour::AddressValue toRepresentation(const Address& value) { return {validated(value.street()), value.labels()}; }

    static Address fromRepresentation(const tour::AddressValue& value) { return {validated(value.street), value.labels}; }

   private:
    static const std::string& validated(const std::string& street) {
        if (street.empty()) {
            throw std::invalid_argument("The street is empty");
        }

        return street;
    }
};

}  // namespace app

#endif
