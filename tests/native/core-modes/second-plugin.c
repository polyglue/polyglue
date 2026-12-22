#include "plugin.h"

// The second library retains a provider through the core it is linked with, which accepts only tickets that core issued.
polyglue_status second_retain(polyglue_token owner, polyglue_token* copy) {
    return polyglue_provider_retain(owner, copy, NULL);
}

polyglue_status second_release(polyglue_token copy) {
    return polyglue_provider_release(copy, NULL);
}

#ifdef POLYGLUE_TEST_BORROWED
// Hands this library's forwarders the table of the core the program owns.
polyglue_status second_attach(const polyglue_bootstrap_table* table) {
    return polyglue_borrow(table);
}
#endif
