#ifndef APP_RATES_CPP_CONVERTER_HPP
#define APP_RATES_CPP_CONVERTER_HPP

#include <cstdint>
#include <rates/Converter.hpp>
#include <rates/Rate.hpp>

namespace app::rates {

// Converts with the basis points of a rate.
class CppConverter final : public Converter {
   public:
    int64_t convert(int64_t cents, Rate rate) override {
        return cents * rate.basis / 10000;
    }
};

}  // namespace app::rates

#endif
