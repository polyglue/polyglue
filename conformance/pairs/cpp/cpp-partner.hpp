#ifndef CONFORMANCE_PAIRS_CPP_PARTNER_HPP
#define CONFORMANCE_PAIRS_CPP_PARTNER_HPP

#include <pairs/Partner.hpp>

#include "cpp-cases.hpp"

namespace conformance::pairs {

// The partner that C++ implements.
class CppPartner final : public Partner {
   public:
    bool nextBool(bool value) override { return CppCases::follow<bool>(CppCases::booleans(), value); }
    std::int8_t nextInt8(std::int8_t value) override { return next(value); }
    std::int16_t nextInt16(std::int16_t value) override { return next(value); }
    std::int32_t nextInt32(std::int32_t value) override { return next(value); }
    std::int64_t nextInt64(std::int64_t value) override { return next(value); }
    std::uint8_t nextUint8(std::uint8_t value) override { return next(value); }
    std::uint16_t nextUint16(std::uint16_t value) override { return next(value); }
    std::uint32_t nextUint32(std::uint32_t value) override { return next(value); }
    std::uint64_t nextUint64(std::uint64_t value) override { return next(value); }
    float nextFloat32(float value) override { return next(value); }
    double nextFloat64(double value) override { return next(value); }
    std::string nextText(std::string value) override { return CppCases::follow(CppCases::texts(), value); }
    std::vector<std::uint8_t> nextBytes(std::vector<std::uint8_t> value) override { return CppCases::follow(CppCases::bytes(), value); }

    bool echoBool(bool value) override { return value; }
    std::int8_t echoInt8(std::int8_t value) override { return value; }
    std::int16_t echoInt16(std::int16_t value) override { return value; }
    std::int32_t echoInt32(std::int32_t value) override { return value; }
    std::int64_t echoInt64(std::int64_t value) override { return value; }
    std::uint8_t echoUint8(std::uint8_t value) override { return value; }
    std::uint16_t echoUint16(std::uint16_t value) override { return value; }
    std::uint32_t echoUint32(std::uint32_t value) override { return value; }
    std::uint64_t echoUint64(std::uint64_t value) override { return value; }
    float echoFloat32(float value) override { return value; }
    double echoFloat64(double value) override { return value; }
    std::string echoText(std::string value) override { return value; }
    std::vector<std::uint8_t> echoBytes(std::vector<std::uint8_t> value) override { return value; }

    std::string malformedText() override { return CppCases::malformedText(); }

   private:
    template <typename T>
    static T next(T value) {
        return CppCases::follow(CppCases::numbers<T>("number"), value);
    }
};

}  // namespace conformance::pairs

#endif
