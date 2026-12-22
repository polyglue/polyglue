#include "plugin.h"

typedef struct {
    polyglue_abi_header header;
} counter_table;

static const counter_table table = {{POLYGLUE_ABI_VERSION, sizeof(counter_table)}};

static void POLYGLUE_CALL destroy_counter(void* cookie) {
    (void)cookie;
}

// The first library opens a context and creates a provider in the core it is linked with.
polyglue_status first_open(polyglue_token* context, polyglue_token* owner) {
    const polyglue_contract_id contract = {{11}};
    const polyglue_provider_descriptor descriptor = {{POLYGLUE_ABI_VERSION, sizeof(polyglue_provider_descriptor)}, contract, &table.header, (void*)&table, destroy_counter, 0, 0};
    const polyglue_status opened = polyglue_context_open(0, context, NULL);

    if (opened != POLYGLUE_OK) {
        return opened;
    }

    return polyglue_provider_create(*context, &descriptor, owner, NULL);
}

polyglue_status first_close(polyglue_token context, polyglue_token owner) {
    const polyglue_status released = polyglue_provider_release(owner, NULL);

    if (released != POLYGLUE_OK) {
        return released;
    }

    const polyglue_status closed = polyglue_context_close(context, NULL);

    if (closed != POLYGLUE_OK) {
        return closed;
    }

    return polyglue_context_release(context, NULL);
}

#ifdef POLYGLUE_TEST_BORROWED
// Hands this library's forwarders the table of the core the program owns.
polyglue_status first_attach(const polyglue_bootstrap_table* table) {
    return polyglue_borrow(table);
}
#endif
