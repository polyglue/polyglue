#ifndef POLYGLUE_CORE_MODES_PLUGIN_H
#define POLYGLUE_CORE_MODES_PLUGIN_H

#include <polyglue/abi.h>

#define POLYGLUE_PLUGIN_EXPORT __attribute__((visibility("default")))

POLYGLUE_PLUGIN_EXPORT polyglue_status first_open(polyglue_token* context, polyglue_token* owner);
POLYGLUE_PLUGIN_EXPORT polyglue_status first_close(polyglue_token context, polyglue_token owner);
POLYGLUE_PLUGIN_EXPORT polyglue_status second_retain(polyglue_token owner, polyglue_token* copy);
POLYGLUE_PLUGIN_EXPORT polyglue_status second_release(polyglue_token copy);

#ifdef POLYGLUE_TEST_BORROWED
#include <polyglue/bootstrap.h>

POLYGLUE_PLUGIN_EXPORT polyglue_status first_attach(const polyglue_bootstrap_table* table);
POLYGLUE_PLUGIN_EXPORT polyglue_status second_attach(const polyglue_bootstrap_table* table);
#endif

#endif
