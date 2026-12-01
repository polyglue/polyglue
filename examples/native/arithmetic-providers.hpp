#ifndef POLYGLUE_ARITHMETIC_PROVIDERS_HPP
#define POLYGLUE_ARITHMETIC_PROVIDERS_HPP

#include "polyglue-native.h"

namespace arithmetic {

// A probe provider written directly against the C table, shared by the Dart and WASM fixtures.
class ArithmeticProviders {
   public:
    // Binds the probe in the process runtime and sets it as the probe service, as a C++ core does at startup.
    static polyglue_status setService();

    // Calls the current probe service through the C ABI and checks every value conversion.
    static polyglue_status verifyService();

   private:
    static polyglue_status verify(polyglue_token owner);
    static polyglue_status POLYGLUE_CALL echo(void* cookie, polyglue_arithmetic_value_sample input, polyglue_arithmetic_value_sample* output, polyglue_error_details** details);
    static polyglue_status POLYGLUE_CALL select(void* cookie, uint64_t input, uint64_t* output, polyglue_error_details** details);
    static polyglue_status POLYGLUE_CALL reset(void* cookie, polyglue_error_details** details);
    static void POLYGLUE_CALL destroy(void* cookie);

    static const polyglue_arithmetic_interface_probe_table nativeTable;
};

}  // namespace arithmetic

#endif
