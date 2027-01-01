#ifndef CONFORMANCE_PAIRS_C_HOST_H
#define CONFORMANCE_PAIRS_C_HOST_H

#include <polyglue/abi.h>
#include <stddef.h>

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

/* The same two functions for views and shared bytes. */
polyglue_status c_host_buffer_partner(polyglue_token* partner);
polyglue_status c_host_verify_buffers(polyglue_token partner, const char* provider, char* message, size_t size);

/* The same two functions for the service slot of Clerk. */
polyglue_status c_host_slot_partner(polyglue_token* partner);
polyglue_status c_host_verify_slots(polyglue_token partner, const char* provider, char* message, size_t size);

/* The same two functions for external types and the types of other modules. */
polyglue_status c_host_travel_partner(polyglue_token* partner);
polyglue_status c_host_verify_travels(polyglue_token partner, const char* provider, char* message, size_t size);

/* Puts a clerk of C in its slot through an attachment of C alone, and closes that attachment. */
polyglue_status c_host_attach(void);
polyglue_status c_host_detach(void);

/* Calls the clerk of a host before it detaches, and finds the slot empty after that. */
polyglue_status c_host_meet_clerk(const char* provider);
polyglue_status c_host_miss_clerk(const char* provider, char* message, size_t size);

#ifdef __cplusplus
}
#endif

#endif
