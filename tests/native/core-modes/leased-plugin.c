#include "leased-plugin.h"

#include "plugin-export.h"

static polyglue_status POLYGLUE_CALL answer(void* cookie, int32_t* result, polyglue_error_details** details) {
    (void)cookie;
    (void)details;
    *result = 42;
    return POLYGLUE_OK;
}

static const leased_table table = {{POLYGLUE_ABI_VERSION, sizeof(leased_table)}, answer};

static void POLYGLUE_CALL destroy_object(void* cookie) {
    ((leased_report*)cookie)->providersDestroyed++;
}

static uint8_t POLYGLUE_CALL is_current(void* cookie) {
    (void)cookie;
    return 1;
}

static polyglue_status POLYGLUE_CALL submit(void* cookie, polyglue_task task) {
    (void)cookie;
    (void)task;
    return POLYGLUE_SCHEDULER_REJECTED;
}

static void POLYGLUE_CALL destroy_executor(void* cookie) {
    ((leased_report*)cookie)->executorsDestroyed++;
}

POLYGLUE_PLUGIN_EXPORT polyglue_status plugin_open(const polyglue_bootstrap_table* core, polyglue_token context, leased_report* report, polyglue_token* attachment, polyglue_token* object) {
    const polyglue_contract_id contract = {{12}};
    const polyglue_executor executor = {{POLYGLUE_ABI_VERSION, sizeof(polyglue_executor)}, report, is_current, submit, destroy_executor};
    const polyglue_provider_descriptor descriptor = {{POLYGLUE_ABI_VERSION, sizeof(polyglue_provider_descriptor)}, contract, &table.header, report, destroy_object, 0, 0};
    polyglue_token scope = context;
    polyglue_status status = core != 0 ? polyglue_borrow(core) : POLYGLUE_OK;

    // An embedded plugin has a core of its own, so it opens a context there.
    if (status == POLYGLUE_OK && scope.ticket == 0) {
        status = polyglue_context_open(0, &scope, 0);
    }

    if (status == POLYGLUE_OK) {
        status = polyglue_context_attach(scope, &executor, POLYGLUE_ENTRY_ANY_THREAD, attachment, 0);
    }

    return status == POLYGLUE_OK ? polyglue_provider_create(*attachment, &descriptor, object, 0) : status;
}

POLYGLUE_PLUGIN_EXPORT polyglue_status plugin_close(polyglue_token attachment, polyglue_token object) {
    polyglue_status status = polyglue_provider_release(object, 0);

    if (status == POLYGLUE_OK) {
        status = polyglue_attachment_close(attachment, 0);
    }

    return status == POLYGLUE_OK ? polyglue_attachment_release(attachment, 0) : status;
}
