#ifndef POLYGLUE_CORE_MODES_LEASED_PLUGIN_H
#define POLYGLUE_CORE_MODES_LEASED_PLUGIN_H

#include <polyglue/abi.h>
#include <polyglue/bootstrap.h>

// The table of the one object a leased plugin provides.
typedef struct leased_table {
    polyglue_abi_header header;
    polyglue_status(POLYGLUE_CALL* answer)(void* cookie, int32_t* result, polyglue_error_details** details);
} leased_table;

// What a plugin reports to the program. The program owns it, so it stays readable after the plugin is gone.
typedef struct leased_report {
    int providersDestroyed;
    int executorsDestroyed;
} leased_report;

// Attaches the plugin and creates its object. The table is null when the plugin finds its core without the program.
typedef polyglue_status (*leased_open)(const polyglue_bootstrap_table* table, polyglue_token context, leased_report* report, polyglue_token* attachment, polyglue_token* object);

// Closes the attachment through the core the plugin uses.
typedef polyglue_status (*leased_close)(polyglue_token attachment, polyglue_token object);

#endif
