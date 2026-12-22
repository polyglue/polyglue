#ifndef CONFORMANCE_PAIRS_C_HOST_H
#define CONFORMANCE_PAIRS_C_HOST_H

#include "pairs.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Creates the partner that C implements. The caller releases it. */
polyglue_status c_host_partner(polyglue_token* partner);

/* Calls every operation of a partner from C and records each passed case. A failure names the case in message, which holds size bytes. */
polyglue_status c_host_verify(polyglue_token partner, const char* provider, char* message, size_t size);

/* The same two functions for dates, times, identifiers, enums and flags. */
polyglue_status c_host_stamp_partner(polyglue_token* partner);
polyglue_status c_host_verify_stamps(polyglue_token partner, const char* provider, char* message, size_t size);

/* The same two functions for collections, records, variants, optional values and results. */
polyglue_status c_host_model_partner(polyglue_token* partner);
polyglue_status c_host_verify_models(polyglue_token partner, const char* provider, char* message, size_t size);

/* The same two functions for interface references and callbacks. */
polyglue_status c_host_object_partner(polyglue_token* partner);
polyglue_status c_host_verify_objects(polyglue_token partner, const char* provider, char* message, size_t size);

/* The same two functions for async operations and streams. */
polyglue_status c_host_flow_partner(polyglue_token* partner);
polyglue_status c_host_verify_flows(polyglue_token partner, const char* provider, char* message, size_t size);

#ifdef __cplusplus
}
#endif

#endif
