#ifndef POLYGLUE_ARITHMETIC_PROVIDERS_HPP
#define POLYGLUE_ARITHMETIC_PROVIDERS_HPP

#include "polyglue-native.h"

namespace arithmetic {

// A probe provider written directly against the C table, shared by the Dart and WASM fixtures.
class ArithmeticProviders {
   public:
    static polyglue_status bind(polyglue_token context, polyglue_token* owner);
    static polyglue_status verify(polyglue_token owner);

   private:
    static polyglue_status POLYGLUE_CALL echo(void* cookie, polyglue_arithmetic_value_sample input, polyglue_arithmetic_value_sample* output);
    static polyglue_status POLYGLUE_CALL select(void* cookie, uint64_t input, uint64_t* output);
    static polyglue_status POLYGLUE_CALL reset(void* cookie);
    static void POLYGLUE_CALL destroy(void* cookie);

    static const polyglue_arithmetic_interface_probe_table nativeTable;
};

}  // namespace arithmetic

#endif
